#include "FrontRoomsRelayBody.h"
#include "FrontRoomsPhotometry.h"

#include "Components/SpotLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ReferenceSkeleton.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    constexpr TCHAR MeshPath[] = TEXT("/Game/FrontRooms/UnityImported/Characters/Relay/Relay_NightShift.Relay_NightShift");
    constexpr TCHAR PosePath[] = TEXT("FrontRooms/RuntimeData/relay-night-shift-poses.json");
    constexpr double MaxResidualCm = .5;

    using FJsonArray = TArray<TSharedPtr<FJsonValue>>;

    const FJsonArray* Array(const FJsonObject& Record, const TCHAR* Key)
    {
        const FJsonArray* Values = nullptr;
        Record.TryGetArrayField(Key, Values);
        return Values;
    }

    bool ReadNumbers(const FJsonArray* Values, int32 First, TArrayView<double> Output)
    {
        if (!Values || First + Output.Num() > Values->Num()) return false;
        for (int32 Index = 0; Index < Output.Num(); ++Index)
        {
            const auto& Value = (*Values)[First + Index];
            if (!Value.IsValid() || !Value->TryGetNumber(Output[Index]) || !FMath::IsFinite(Output[Index])) return false;
        }
        return true;
    }

    bool ReadVector(const FJsonArray* Values, int32 First, FVector& Vector)
    {
        double XYZ[3];
        if (!ReadNumbers(Values, First, XYZ)) return false;
        Vector = FVector(XYZ[0], XYZ[1], XYZ[2]);
        return true;
    }

    const FJsonObject* Object(const TSharedPtr<FJsonValue>& Value)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        return Value.IsValid() && Value->TryGetObject(Entry) && Entry && Entry->IsValid() ? Entry->Get() : nullptr;
    }

    double Determinant(const double (&M)[3][3])
    {
        return M[0][0] * (M[1][1] * M[2][2] - M[1][2] * M[2][1])
            - M[0][1] * (M[1][0] * M[2][2] - M[1][2] * M[2][0])
            + M[0][2] * (M[1][0] * M[2][1] - M[1][1] * M[2][0]);
    }

    struct FArmatureBasis
    {
        FVector Axes[3] = { FVector::ZeroVector, FVector::ZeroVector, FVector::ZeroVector };
        double Scale = 0.0;
        double Sign = 1.0;
        FVector Origin = FVector::ZeroVector;
        double Residual = 0.0;

        FVector Map(FVector Value) const
        {
            return FVector(Axes[0].Dot(Value), Axes[1].Dot(Value), Axes[2].Dot(Value));
        }

        FQuat MapRotation(const FQuat& Rotation) const
        {
            // Quaternion vector elements are axial. A reflected coordinate system changes their sign.
            const FVector Axial = Sign * Map(FVector(Rotation.X, Rotation.Y, Rotation.Z));
            return FQuat(Axial.X, Axial.Y, Axial.Z, Rotation.W).GetNormalized();
        }
    };

    // Same covariance fit and signed-axis snapping as the Unity pose set.
    bool MeasureAxes(TConstArrayView<FVector> Source, TConstArrayView<FVector> Mesh, FArmatureBasis& Fit)
    {
        if (Source.Num() < 4 || Source.Num() != Mesh.Num()) return false;
        FVector SourceCenter = FVector::ZeroVector, MeshCenter = FVector::ZeroVector;
        for (int32 Index = 0; Index < Source.Num(); ++Index)
        {
            SourceCenter += Source[Index];
            MeshCenter += Mesh[Index];
        }
        SourceCenter /= Source.Num();
        MeshCenter /= Mesh.Num();

        double H[3][3] = {}, G[3][3] = {};
        for (int32 Index = 0; Index < Source.Num(); ++Index)
        {
            const FVector B = Source[Index] - SourceCenter, U = Mesh[Index] - MeshCenter;
            for (int32 Row = 0; Row < 3; ++Row)
            {
                for (int32 Col = 0; Col < 3; ++Col)
                {
                    H[Row][Col] += U[Row] * B[Col];
                    G[Row][Col] += B[Row] * B[Col];
                }
            }
        }

        const double Det = Determinant(G);
        if (FMath::Abs(Det) < 1e-12) return false;
        double Inverse[3][3] = {}, A[3][3] = {};
        for (int32 Row = 0; Row < 3; ++Row)
        {
            for (int32 Col = 0; Col < 3; ++Col)
            {
                // Cyclic minors account for cofactor signs and are transposed for the inverse.
                Inverse[Row][Col] = (G[(Col + 1) % 3][(Row + 1) % 3] * G[(Col + 2) % 3][(Row + 2) % 3]
                    - G[(Col + 1) % 3][(Row + 2) % 3] * G[(Col + 2) % 3][(Row + 1) % 3]) / Det;
            }
        }
        for (int32 Row = 0; Row < 3; ++Row)
            for (int32 Col = 0; Col < 3; ++Col)
                for (int32 Index = 0; Index < 3; ++Index) A[Row][Col] += H[Row][Index] * Inverse[Index][Col];

        const double Orientation = Determinant(A);
        if (!FMath::IsFinite(Orientation) || FMath::Abs(Orientation) < 1e-9) return false;
        Fit.Scale = FMath::Pow(FMath::Abs(Orientation), 1.0 / 3.0);
        bool Used[3] = {};
        for (int32 Row = 0; Row < 3; ++Row)
        {
            int32 Best = 0;
            for (int32 Candidate = 1; Candidate < 3; ++Candidate)
                if (FMath::Abs(A[Row][Candidate]) > FMath::Abs(A[Row][Best])) Best = Candidate;
            if (Used[Best]) return false;
            Used[Best] = true;
            Fit.Axes[Row][Best] = A[Row][Best] >= 0.0 ? 1.0 : -1.0;
        }
        Fit.Sign = Fit.Axes[0].Dot(Fit.Axes[1].Cross(Fit.Axes[2]));
        Fit.Origin = MeshCenter - Fit.Scale * Fit.Map(SourceCenter);
        for (int32 Index = 0; Index < Source.Num(); ++Index)
        {
            const FVector Projected = Fit.Scale * Fit.Map(Source[Index]) + Fit.Origin;
            Fit.Residual = FMath::Max(Fit.Residual, (Projected - Mesh[Index]).Length());
        }
        return Fit.Residual <= MaxResidualCm;
    }

    float Smooth(float Start, float End, float Value)
    {
        const float T = FMath::Clamp((Value - Start) / (End - Start), 0.f, 1.f);
        return T * T * (3.f - 2.f * T);
    }
}

UFrontRoomsRelayBodyComponent::UFrontRoomsRelayBodyComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetGenerateOverlapEvents(false);
    SetCanEverAffectNavigation(false);
}

bool UFrontRoomsRelayBodyComponent::InitializeBody(FString& Error)
{
    if (bReady) return true;
    FString Json;
    const FString Path = FPaths::ProjectContentDir() / PosePath;
    auto* Mesh = LoadObject<USkeletalMesh>(nullptr, MeshPath);
    if (!Mesh || !FFileHelper::LoadFileToString(Json, *Path))
    {
        Error = FString::Printf(TEXT("Relay requires its Night Shift mesh and authored pose file %s."), *Path);
        return false;
    }
    const FReferenceSkeleton& Skeleton = Mesh->GetRefSkeleton();
    if (!ReadPoses(Json, Skeleton, Error)) return false;

    BindReport.Lods = Mesh->GetLODNum();
    const FQuat ModelFrame = FRotationMatrix::MakeFromXZ(BindReport.ModelForward, BindReport.ModelUp).ToQuat();
    SetRelativeRotation(ModelFrame.Inverse());
    SetRelativeLocation(ModelFrame.UnrotateVector(-BindReport.OriginCm));
    SetSkinnedAssetAndUpdate(Mesh, true);
    bReady = true;
    ResetArrival(290.f);
    bReady = UpdateBody({});
    if (!bReady) Error = TEXT("Relay failed to initialize its skeletal transforms.");
    return bReady;
}

bool UFrontRoomsRelayBodyComponent::ReadPoses(const FString& Json, const FReferenceSkeleton& Skeleton, FString& Error)
{
    Bones.Reset();
    Poses.Reset();
    Locators.Reset();
    TopMarkers.Reset();
    BindReport = {};
    TSharedPtr<FJsonObject> Document;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Document) || !Document.IsValid())
    {
        Error = TEXT("Relay pose JSON is invalid.");
        return false;
    }

    double Version = 0;
    FString Space;
    if (!Document->TryGetNumberField(TEXT("version"), Version) || Version != 1 ||
        !Document->TryGetStringField(TEXT("space"), Space) || Space != TEXT("blender_armature"))
    {
        Error = TEXT("Relay pose data use an unsupported version or coordinate space.");
        return false;
    }
    const FJsonArray* JsonBones = Array(*Document, TEXT("bones"));
    const FJsonArray* JsonPoses = Array(*Document, TEXT("poses"));
    const FJsonArray* JsonLocators = Array(*Document, TEXT("locators"));
    if (!JsonBones || !JsonPoses || !JsonLocators || JsonBones->Num() < 4 || JsonPoses->IsEmpty())
    {
        Error = TEXT("Relay pose data are missing bone, pose or locator arrays.");
        return false;
    }

    const TArray<FTransform>& RefLocal = Skeleton.GetRefBonePose();
    RefComponent.SetNum(RefLocal.Num());
    for (int32 Index = 0; Index < RefLocal.Num(); ++Index)
    {
        const int32 Parent = Skeleton.GetParentIndex(Index);
        RefComponent[Index] = Parent == INDEX_NONE ? RefLocal[Index] : RefLocal[Index] * RefComponent[Parent];
    }
    TMap<FName, int32> BoneIndices;
    TArray<FVector> Source, Mesh;
    MeshToSource.Init(INDEX_NONE, RefLocal.Num());
    for (const auto& Value : *JsonBones)
    {
        const FJsonObject* Entry = Object(Value);
        FString Name, Parent;
        FVector Bind;
        if (!Entry || !Entry->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty()
            || !ReadVector(Array(*Entry, TEXT("bind")), 0, Bind))
        {
            Error = TEXT("Relay has an invalid authored bone record.");
            return false;
        }
        Entry->TryGetStringField(TEXT("parent"), Parent);
        const FName BoneName(*Name);
        const int32 MeshIndex = Skeleton.FindBoneIndex(BoneName);
        const int32* ParentIndex = BoneIndices.Find(FName(*Parent));
        if (BoneIndices.Contains(BoneName) || MeshIndex == INDEX_NONE || (!Parent.IsEmpty() && !ParentIndex))
        {
            Error = FString::Printf(TEXT("Relay could not map authored bone '%s' with parent '%s'."), *Name, *Parent);
            return false;
        }
        const int32 NativeIndex = Bones.Add({ BoneName, ParentIndex ? *ParentIndex : INDEX_NONE, MeshIndex, Bind });
        BoneIndices.Add(BoneName, NativeIndex);
        MeshToSource[MeshIndex] = NativeIndex;
        Source.Add(Bind);
        Mesh.Add(RefComponent[MeshIndex].GetLocation());
    }

    FArmatureBasis Basis;
    if (!MeasureAxes(Source, Mesh, Basis))
    {
        Error = FString::Printf(TEXT("Relay reference heads could not match the authored armature within %.2f cm (residual %.4f cm)."),
            MaxResidualCm, Basis.Residual);
        return false;
    }
    BindReport.ScaleCm = Basis.Scale;
    BindReport.ResidualCm = Basis.Residual;
    BindReport.OriginCm = Basis.Origin;
    BindReport.ModelLeft = Basis.Map(FVector::ForwardVector);
    BindReport.ModelForward = Basis.Map(-FVector::RightVector);
    BindReport.ModelUp = Basis.Map(FVector::UpVector);

    for (const auto& Value : *JsonPoses)
    {
        const FJsonObject* Entry = Object(Value);
        FString Name;
        double Face = 0;
        const FJsonArray* Rotation = Entry ? Array(*Entry, TEXT("rot")) : nullptr;
        const FJsonArray* Offset = Entry ? Array(*Entry, TEXT("off")) : nullptr;
        if (!Entry || !Entry->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty() ||
            !Entry->TryGetNumberField(TEXT("faceLift"), Face) || (Face != 0 && Face != 1) ||
            !Rotation || Rotation->Num() != Bones.Num() * 4 || !Offset || Offset->Num() != Bones.Num() * 3 ||
            FindPose(FName(*Name), static_cast<int32>(Face)) != INDEX_NONE)
        {
            Error = FString::Printf(TEXT("Relay has a missing, inconsistent or duplicate pose '%s'."), *Name);
            return false;
        }
        FPose& Pose = Poses.AddDefaulted_GetRef();
        Pose.Name = FName(*Name);
        Pose.FaceLift = static_cast<int32>(Face);
        for (int32 Index = 0; Index < Bones.Num(); ++Index)
        {
            double Q[4];
            FVector O;
            if (!ReadNumbers(Rotation, Index * 4, Q) || !ReadVector(Offset, Index * 3, O))
            {
                Error = FString::Printf(TEXT("Relay pose '%s' contains an invalid bone transform."), *Name);
                return false;
            }
            const FQuat RotationValue(Q[0], Q[1], Q[2], Q[3]);
            if (FMath::Abs(RotationValue.SizeSquared() - 1.0) > .005)
            {
                Error = FString::Printf(TEXT("Relay pose '%s' contains a non-unit authored bone rotation."), *Name);
                return false;
            }
            Pose.Deltas.Add(Basis.MapRotation(RotationValue));
            Pose.Offsets.Add(Basis.Scale * Basis.Map(O) + (Bones[Index].Parent == INDEX_NONE ? Basis.Origin : FVector::ZeroVector));
        }
    }

    Standard[0] = FindPose(TEXT("std"));
    Standard[1] = FindPose(TEXT("std"), 1);
    Listen[0] = FindPose(TEXT("listen_std"));
    Listen[1] = FindPose(TEXT("listen_std"), 1);
    Low[0] = FindPose(TEXT("low"));
    Low[1] = FindPose(TEXT("low"), 1);
    Tall = FindPose(TEXT("tall"));
    Door[0] = FindPose(TEXT("door_in"));
    Door[1] = FindPose(TEXT("door_mid"));
    Door[2] = FindPose(TEXT("door_out"));
    if (Standard[0] == INDEX_NONE || Low[0] == INDEX_NONE || Tall == INDEX_NONE ||
        Door[0] == INDEX_NONE || Door[1] == INDEX_NONE || Door[2] == INDEX_NONE)
    {
        Error = TEXT("Relay pose keys are missing a required room or door pose.");
        return false;
    }
    if (Standard[1] == INDEX_NONE) Standard[1] = Standard[0];
    if (Listen[0] == INDEX_NONE) Listen[0] = Standard[0];
    if (Listen[1] == INDEX_NONE) Listen[1] = Listen[0] == Standard[0] ? Standard[1] : Listen[0];
    if (Low[1] == INDEX_NONE) Low[1] = Low[0];

    const TSharedPtr<FJsonObject>* DoorData = nullptr;
    if (Document->TryGetObjectField(TEXT("door"), DoorData) && DoorData && DoorData->IsValid())
    {
        double In = 0, Out = 0;
        if ((*DoorData)->TryGetNumberField(TEXT("sIn"), In) && (*DoorData)->TryGetNumberField(TEXT("sOut"), Out)
            && FMath::IsFinite(In) && FMath::IsFinite(Out) && In < 0.0 && Out > 0.0)
        {
            DoorInCm = static_cast<float>(In * 100.0);
            DoorOutCm = static_cast<float>(Out * 100.0);
        }
    }
    for (const auto& Value : *JsonLocators)
    {
        const FJsonObject* Entry = Object(Value);
        FString Name, Bone;
        FVector Position, Direction;
        if (!Entry || !Entry->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty() ||
            !Entry->TryGetStringField(TEXT("bone"), Bone) ||
            !ReadVector(Array(*Entry, TEXT("pos")), 0, Position) ||
            !ReadVector(Array(*Entry, TEXT("dir")), 0, Direction))
        {
            Error = TEXT("Relay has an invalid authored locator record.");
            return false;
        }
        const int32* BoneIndex = BoneIndices.Find(FName(*Bone));
        if (!BoneIndex) continue;
        const int32 Index = Locators.Add({ FName(*Name), *BoneIndex, Basis.Scale * Basis.Map(Position - Bones[*BoneIndex].SourceBind),
            Basis.Map(Direction).GetSafeNormal() });
        if (Name.StartsWith(TEXT("top_")) || Name == TEXT("hood_front_top")) TopMarkers.Add(Index);
    }

    const int32* PelvisBone = BoneIndices.Find(FName(TEXT("pelvis")));
    const int32* ShrugBone = BoneIndices.Find(FName(TEXT("shrug")));
    if (!ShrugBone) ShrugBone = BoneIndices.Find(FName(TEXT("chest")));
    if (!PelvisBone || !ShrugBone || TopMarkers.IsEmpty())
    {
        Error = TEXT("Relay pose lacks the landmarks for ceiling clearance.");
        return false;
    }
    Pelvis = *PelvisBone;
    Shrug = *ShrugBone;
    UnderPelvis.Init(false, Bones.Num());
    for (int32 Index = 0; Index < Bones.Num(); ++Index)
    {
        const int32 Parent = Bones[Index].Parent;
        UnderPelvis[Index] = Index == Pelvis || (Parent != INDEX_NONE && UnderPelvis[Parent]);
    }

    BindReport.Bones = Bones.Num();
    BindReport.Poses = Poses.Num();
    Positions.Init(FVector::ZeroVector, Bones.Num());
    Deltas.SetNum(Bones.Num());
    MeshPose.SetNum(RefLocal.Num());
    return BindGait(BoneIndices, *Document, Error);
}

int32 UFrontRoomsRelayBodyComponent::FindPose(FName Name, int32 FaceLift) const
{
    return Poses.IndexOfByPredicate([=](const FPose& Pose) { return Pose.Name == Name && Pose.FaceLift == FaceLift; });
}

void UFrontRoomsRelayBodyComponent::ResetArrival(float CeilingCm)
{
    SmoothHeightCm = FMath::IsFinite(CeilingCm) && CeilingCm > 0.f ? CeilingCm : 290.f;
    ListenWeight = 1.f;
    Lens.Reset();
    ResetGait();
    ResetHead();
    LastLensLevel = -1.f;
    if (LensSpot) LensSpot->SetVisibility(false);
}

bool UFrontRoomsRelayBodyComponent::UpdateBody(const FFrontRoomsRelayBodyInput& Input)
{
    if (!bReady || !GetSkinnedAsset() || !FMath::IsFinite(Input.CeilingCm) || Input.CeilingCm <= 0.f ||
        !FMath::IsFinite(Input.DeltaSeconds) || !FMath::IsFinite(Input.FaceLift) ||
        !FMath::IsFinite(Input.DoorWeight) || !FMath::IsFinite(Input.DoorTravelCm) ||
        (Input.LookWorld && Input.LookWorld->ContainsNaN()) || (Input.ViewerWorld && Input.ViewerWorld->ContainsNaN()))
        return false;

    const float DeltaSeconds = FMath::Clamp(Input.DeltaSeconds, 0.f, .1f);
    const bool bWalking = PrepareGait(Input, DeltaSeconds);
    const float Tau = Input.CeilingCm < SmoothHeightCm ? .25f : 1.f;
    SmoothHeightCm = FMath::Lerp(SmoothHeightCm, Input.CeilingCm, 1.f - FMath::Exp(-DeltaSeconds / Tau));
    const bool bListening = Input.State == EFrontRoomsRelayRigState::Listen || Input.State == EFrontRoomsRelayRigState::Search;
    const EFrontRoomsRelayBodyHold Hold = Input.State == EFrontRoomsRelayRigState::Listen ? Input.Hold : EFrontRoomsRelayBodyHold::None;
    if (Hold == EFrontRoomsRelayBodyHold::LockOn)
        ListenWeight = FMath::Max(0.f, ListenWeight - DeltaSeconds / .28f);
    else if (Hold != EFrontRoomsRelayBodyHold::Almost)
        ListenWeight = FMath::Clamp(ListenWeight + (bListening ? DeltaSeconds : -DeltaSeconds) / .25f, 0.f, 1.f);
    const float LowWeight = 1.f - Smooth(240.f, 290.f, SmoothHeightCm);
    const float TallWeight = Smooth(400.f, 520.f, SmoothHeightCm);
    const float StdWeight = FMath::Max(0.f, 1.f - LowWeight - TallWeight);
    const float FaceLift = FMath::Clamp(Input.FaceLift, 0.f, 1.f);
    const float DoorWeight = FMath::Clamp(Input.DoorWeight, 0.f, 1.f);
    const float Room = 1.f - DoorWeight;
    const float* Step = Input.bRunning ? RunStepCm : WalkStepCm;
    const float StepCm = LowWeight * Step[0] + StdWeight * Step[1] + TallWeight * Step[2];
    const float GaitSeconds = Hold == EFrontRoomsRelayBodyHold::None ? .3f : .12f;
    GaitWeight = FMath::Clamp(GaitWeight + (bWalking ? DeltaSeconds : -DeltaSeconds) / GaitSeconds, 0.f, 1.f);

    struct FSlot { int32 Pose; float Weight; };
    TArray<FSlot, TInlineAllocator<10>> Slots;
    const auto AddSlot = [&](int32 Key, float Weight)
    {
        if (Weight <= 1e-5f) return;
        if (FSlot* Existing = Slots.FindByPredicate([Key](const FSlot& Slot) { return Slot.Pose == Key; }))
            Existing->Weight += Weight;
        else Slots.Add({ Key, Weight });
    };
    AddSlot(Low[0], Room * LowWeight * (1.f - FaceLift));
    AddSlot(Low[1], Room * LowWeight * FaceLift);
    AddSlot(Standard[0], Room * StdWeight * (1.f - ListenWeight) * (1.f - FaceLift));
    AddSlot(Standard[1], Room * StdWeight * (1.f - ListenWeight) * FaceLift);
    AddSlot(Listen[0], Room * StdWeight * ListenWeight * (1.f - FaceLift));
    AddSlot(Listen[1], Room * StdWeight * ListenWeight * FaceLift);
    AddSlot(Tall, Room * TallWeight);
    if (DoorWeight > 0.f)
    {
        const bool bEntry = Input.DoorTravelCm <= 0.f;
        const float Along = bEntry ? Smooth(DoorInCm, 0.f, Input.DoorTravelCm) : Smooth(0.f, DoorOutCm, Input.DoorTravelCm);
        AddSlot(Door[bEntry ? 0 : 1], DoorWeight * (1.f - Along));
        AddSlot(Door[bEntry ? 1 : 2], DoorWeight * Along);
    }
    if (Slots.IsEmpty()) AddSlot(Standard[0], 1.f);

    int32 Best = 0;
    float Total = 0.f;
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        if (Slots[Index].Weight > Slots[Best].Weight) Best = Index;
        Total += Slots[Index].Weight;
    }
    const FPose& Reference = Poses[Slots[Best].Pose];
    TArray<FVector, TInlineAllocator<40>> BlendedOffsets;
    BlendedOffsets.SetNumUninitialized(Bones.Num());
    for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
    {
        FVector Offset = FVector::ZeroVector;
        FQuat Rotation(0., 0., 0., 0.);
        for (const FSlot& Slot : Slots)
        {
            const FPose& Pose = Poses[Slot.Pose];
            const FQuat& Q = Pose.Deltas[Bone];
            const double Weight = Slot.Weight / Total;
            Rotation += Q * ((Q | Reference.Deltas[Bone]) < 0.0 ? -Weight : Weight);
            Offset += Pose.Offsets[Bone] * Weight;
        }
        Deltas[Bone] = Rotation.GetNormalized();
        BlendedOffsets[Bone] = Offset;
    }
    ApplyGaitSwing(Input.bRunning, DoorWeight);
    ApplyHead(Input, Hold, DeltaSeconds, DoorWeight);
    for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
    {
        const int32 Parent = Bones[Bone].Parent;
        Positions[Bone] = Parent == INDEX_NONE ? BlendedOffsets[Bone] : Positions[Parent] + Deltas[Parent].RotateVector(BlendedOffsets[Bone]);
    }

    double TopCm = BindReport.ModelUp.Dot(Positions[Shrug] - BindReport.OriginCm);
    for (const int32 Index : TopMarkers)
        TopCm = FMath::Max(TopCm, BindReport.ModelUp.Dot(LocatorPosition(Locators[Index]) - BindReport.OriginCm));
    const double PinWeight = Smooth(.4f, .6f, LowWeight + StdWeight) * Room;
    const double PinCm = FMath::Clamp(SmoothHeightCm - 2.0 - TopCm, -12.0, 2.0) * PinWeight;
    for (int32 Bone = 0; Bone < Bones.Num(); ++Bone)
        if (UnderPelvis[Bone]) Positions[Bone] += BindReport.ModelUp * PinCm;
    ApplyCatch(Input, Hold);
    ApplyGaitLegs(DeltaSeconds, bWalking, Input.bRunning, StepCm, DoorWeight, PinCm);

    const FReferenceSkeleton& Skeleton = GetSkinnedAsset()->GetRefSkeleton();
    const auto& RefLocal = Skeleton.GetRefBonePose();
    if (BoneSpaceTransforms.Num() != RefLocal.Num() && !AllocateTransformData()) return false;
    for (int32 Index = 0; Index < RefLocal.Num(); ++Index)
    {
        const int32 Source = MeshToSource[Index];
        const int32 Parent = Skeleton.GetParentIndex(Index);
        if (Source != INDEX_NONE)
        {
            const FQuat Rotation = (Deltas[Source] * RefComponent[Index].GetRotation()).GetNormalized();
            MeshPose[Index] = FTransform(Rotation, Positions[Source], RefComponent[Index].GetScale3D());
            BoneSpaceTransforms[Index] = Parent == INDEX_NONE ? MeshPose[Index] : MeshPose[Index].GetRelativeTransform(MeshPose[Parent]);
        }
        else
        {
            MeshPose[Index] = Parent == INDEX_NONE ? RefLocal[Index] : RefLocal[Index] * MeshPose[Parent];
            BoneSpaceTransforms[Index] = RefLocal[Index];
        }
    }
    RefreshBoneTransforms();
    return true;
}

bool UFrontRoomsRelayBodyComponent::UpdateLens(const FFrontRoomsRelayLensInput& Input)
{
    if (!bReady || !FMath::IsFinite(Input.DeltaSeconds)) return false;
    if (Input.bSearchSnap) Lens.SearchSnap(Input.bReducedFlashing);
    if (Input.bDoorBlow) Lens.DoorBlow(Input.bFinalDoorBlow, Input.bReducedFlashing);
    Lens.Tick(FMath::Clamp(Input.DeltaSeconds, 0.f, .1f), Input.Motion, Input.bReducedFlashing, Input.bAllowWalkLight, Input.bInDark);

    const FName EmissionName(TEXT("RelayLensEmission"));
    if (!LensMaterial)
    {
        const int32 Slot = GetMaterialIndex(TEXT("Creature_LensOpal"));
        UMaterialInterface* Material = Slot != INDEX_NONE ? GetMaterial(Slot) : nullptr;
        FLinearColor Existing;
        if (Material && Material->GetVectorParameterValue(FMaterialParameterInfo(EmissionName), Existing))
            LensMaterial = CreateDynamicMaterialInstance(Slot);
    }
    const float Level = Lens.Level();
    if (LensMaterial && FMath::Abs(LastLensLevel - Level) > .0005f)
    {
        const FLinearColor FullEmission = FLinearColor::FromSRGBColor(FColor(204, 194, 166));
        LensMaterial->SetVectorParameterValue(EmissionName,
            FLinearColor(FullEmission.R * Level, FullEmission.G * Level, FullEmission.B * Level, 1.f));
        LastLensLevel = Level;
    }

    if (Lens.LightOn())
    {
        FVector Position, Direction;
        if (!GetBodyLocator(TEXT("lens"), Position, Direction)) return false;
        if (!LensSpot)
        {
            AActor* Owner = GetOwner();
            if (!IsValid(Owner)) return false;
            LensSpot = NewObject<USpotLightComponent>(Owner, NAME_None, RF_Transient);
            Owner->AddInstanceComponent(LensSpot);
            LensSpot->SetupAttachment(this);
            LensSpot->SetMobility(EComponentMobility::Movable);
            LensSpot->SetIntensityUnits(ELightUnits::Lumens);
            LensSpot->SetInnerConeAngle(35.f);
            LensSpot->SetOuterConeAngle(70.f);
            LensSpot->SetCastShadows(false);
            LensSpot->SetLightColor(FLinearColor::FromSRGBColor(FColor(255, 237, 204)));
            LensSpot->RegisterComponent();
        }
        const float FullSpotLumens = FrontRoomsPhotometry::SpotLumens(1.6f, LensSpot->OuterConeAngle);
        LensSpot->SetWorldLocationAndRotation(Position + Direction * 3.f, Direction.Rotation());
        LensSpot->SetAttenuationRadius(Lens.LightRangeMetres() * 100.f);
        LensSpot->SetIntensity(FullSpotLumens * Lens.LightLevel());
        LensSpot->SetVisibility(true);
    }
    else if (LensSpot)
    {
        LensSpot->SetVisibility(false);
        LensSpot->SetIntensity(0.f);
    }
    return LensMaterial != nullptr;
}

void UFrontRoomsRelayBodyComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    if (IsValid(LensSpot)) LensSpot->DestroyComponent();
    LensSpot = nullptr;
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

FVector UFrontRoomsRelayBodyComponent::LocatorPosition(const FLocator& Locator) const
{
    return Positions[Locator.Bone] + Deltas[Locator.Bone].RotateVector(Locator.Offset);
}

bool UFrontRoomsRelayBodyComponent::GetBodyLocator(FName Name, FVector& WorldPosition, FVector& WorldDirection) const
{
    if (!bReady) return false;
    const FLocator* Locator = Locators.FindByPredicate([Name](const FLocator& Entry) { return Entry.Name == Name; });
    if (!Locator) return false;
    WorldPosition = GetComponentTransform().TransformPosition(LocatorPosition(*Locator));
    WorldDirection = GetComponentTransform().TransformVectorNoScale(Deltas[Locator->Bone].RotateVector(Locator->Direction));
    return true;
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayBodyTest, "FrontRooms.Relay.Body",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayBodyTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay body test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Relay body test actor"), Owner)) return false;
    auto* Body = NewObject<UFrontRoomsRelayBodyComponent>(Owner);
    Owner->AddInstanceComponent(Body);
    Owner->SetRootComponent(Body);
    Body->RegisterComponent();
    FString Error;
    if (!Body->InitializeBody(Error))
    {
        AddError(Error);
        return false;
    }

    const FFrontRoomsRelayBindReport& Fit = Body->ReadBindReport();
    AddInfo(FString::Printf(TEXT("Night Shift bones %d poses %d LODs %d, bind scale %.9f cm/m residual %.9f cm origin %s"),
        Fit.Bones, Fit.Poses, Fit.Lods, Fit.ScaleCm, Fit.ResidualCm, *Fit.OriginCm.ToString()));
    TestEqual(TEXT("Authored bones"), Fit.Bones, 36);
    TestEqual(TEXT("Authored pose keys"), Fit.Poses, 10);
    TestEqual(TEXT("Imported skeletal LODs"), Fit.Lods, 3);
    TestTrue(TEXT("Reference skeleton fits the authored centimetre scale"),
        FMath::Abs(Fit.ScaleCm - 100.) < .1 && Fit.ResidualCm <= .5);
    TestTrue(TEXT("Body preserves the imported skinned asset"), Body->GetSkinnedAsset() != nullptr);

    const FTransform BodyTransform = Body->GetComponentTransform();
    const auto CheckLens = [&](const TCHAR* Label, double X, double Z)
    {
        FVector Position, Direction;
        if (!TestTrue(Label, Body->GetBodyLocator(TEXT("lens"), Position, Direction))) return;
        TestTrue(FString(Label) + TEXT(" authored position"), FMath::Abs(Position.X - X) < .15 && FMath::Abs(Position.Z - Z) < .15);
        TestTrue(FString(Label) + TEXT(" points forward and down"), Direction.X > .85 && Direction.Z < -.2);
    };
    // Numerically evaluated from the source JSON, Blender armature convention, and Unity’s original blend/pin rules.
    CheckLens(TEXT("Standard listen"), 78.0287, 172.7898);
    FFrontRoomsRelayBodyInput Input;
    Input.FaceLift = 1.f;
    TestTrue(TEXT("Update face lift"), Body->UpdateBody(Input));
    CheckLens(TEXT("Raised listen"), 72.0297, 202.7885);

    Input.FaceLift = 0.f;
    Input.CeilingCm = 520.f;
    Body->ResetArrival(Input.CeilingCm);
    TestTrue(TEXT("Update tall room"), Body->UpdateBody(Input));
    CheckLens(TEXT("Tall room"), 59.9993, 292.1418);

    Input.DoorWeight = 1.f;
    constexpr float Travels[] = { -62.f, 0.f, 60.f };
    constexpr double LensX[] = { 108.0045, 98.0065, 70.0074 };
    constexpr double LensZ[] = { 145.1406, 148.1398, 174.1409 };
    for (int32 Phase = 0; Phase < 3; ++Phase)
    {
        Input.DoorTravelCm = Travels[Phase];
        TestTrue(TEXT("Update door pose"), Body->UpdateBody(Input));
        const FString Label = FString::Printf(TEXT("Door phase %d"), Phase);
        CheckLens(*Label, LensX[Phase], LensZ[Phase]);
    }

    TestTrue(TEXT("Pose update leaves the mounted body frame in place"), Body->GetComponentTransform().Equals(BodyTransform));
    TestTrue(TEXT("Pose updates skin bones rather than just locators"),
        FMath::Abs(Body->GetBoneLocationByName(TEXT("head"), EBoneSpaces::WorldSpace).Z - LensZ[2]) > 1.);
    return !HasAnyErrors();
}
#endif

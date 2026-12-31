#include "FrontRoomsRelayPose.h"

#include "Dom/JsonObject.h"
#include "Math/RotationMatrix.h"
#include "ReferenceSkeleton.h"
#include "Serialization/JsonSerializer.h"

namespace
{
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

    float Ease(float T) { return T * T * (3.f - 2.f * T); }

    float Smooth(float Start, float End, float Value) { return Ease(FMath::Clamp((Value - Start) / (End - Start), 0.f, 1.f)); }
}

bool FFrontRoomsRelayRig::Read(const FString& Json, const FReferenceSkeleton& Skeleton, FString& Error)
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
    return BindGait(BoneIndices, *Document, Error);
}

int32 FFrontRoomsRelayRig::FindPose(FName Name, int32 FaceLift) const
{
    return Poses.IndexOfByPredicate([=](const FPose& Pose) { return Pose.Name == Name && Pose.FaceLift == FaceLift; });
}

const FFrontRoomsRelayRig::FLocator* FFrontRoomsRelayRig::FindLocator(FName Name) const
{
    return Locators.FindByPredicate([Name](const FLocator& Entry) { return Entry.Name == Name; });
}

FTransform FFrontRoomsRelayRig::Mount() const
{
    const FQuat ModelFrame = FRotationMatrix::MakeFromXZ(BindReport.ModelForward, BindReport.ModelUp).ToQuat();
    return FTransform(ModelFrame.Inverse(), ModelFrame.UnrotateVector(-BindReport.OriginCm));
}

void FFrontRoomsRelayPoser::Bind(TSharedRef<const FFrontRoomsRelayRig> InRig)
{
    Rig = InRig;
    Positions.Init(FVector::ZeroVector, Rig->Bones.Num());
    Deltas.Init(FQuat::Identity, Rig->Bones.Num());
}

void FFrontRoomsRelayPoser::Reset(const FTransform& InModel, float CeilingCm)
{
    Model = InModel;
    SmoothHeightCm = FMath::IsFinite(CeilingCm) && CeilingCm > 0.f ? CeilingCm : 290.f;
    ListenWeight = 1.f;
    ResetGait();
    ResetHead();
}

bool FFrontRoomsRelayPoser::Update(const FFrontRoomsRelayBodyInput& Input, const FTransform& InModel,
    const FFrontRoomsRelayCarried* Carried, const FFrontRoomsRelayPoser* Lead)
{
    if (!Rig || !FMath::IsFinite(Input.CeilingCm) || Input.CeilingCm <= 0.f ||
        !FMath::IsFinite(Input.DeltaSeconds) || !FMath::IsFinite(Input.FaceLift) ||
        !FMath::IsFinite(Input.DoorWeight) || !FMath::IsFinite(Input.DoorTravelCm) ||
        (Input.LookWorld && Input.LookWorld->ContainsNaN()) || (Input.ViewerWorld && Input.ViewerWorld->ContainsNaN()))
        return false;

    Model = InModel;
    bHeadSnapped = false;
    const FFrontRoomsRelayRig& R = *Rig;
    const float DeltaSeconds = FMath::Clamp(Input.DeltaSeconds, 0.f, .1f);
    const bool bWalking = PrepareGait(Input, DeltaSeconds, Carried);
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
    const float* Step = Input.bRunning ? R.RunStepCm : R.WalkStepCm;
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
    AddSlot(R.Low[0], Room * LowWeight * (1.f - FaceLift));
    AddSlot(R.Low[1], Room * LowWeight * FaceLift);
    AddSlot(R.Standard[0], Room * StdWeight * (1.f - ListenWeight) * (1.f - FaceLift));
    AddSlot(R.Standard[1], Room * StdWeight * (1.f - ListenWeight) * FaceLift);
    AddSlot(R.Listen[0], Room * StdWeight * ListenWeight * (1.f - FaceLift));
    AddSlot(R.Listen[1], Room * StdWeight * ListenWeight * FaceLift);
    AddSlot(R.Tall, Room * TallWeight);
    if (DoorWeight > 0.f)
    {
        const bool bEntry = Input.DoorTravelCm <= 0.f;
        const float Along = bEntry ? Smooth(R.DoorInCm, 0.f, Input.DoorTravelCm) : Smooth(0.f, R.DoorOutCm, Input.DoorTravelCm);
        AddSlot(R.Door[bEntry ? 0 : 1], DoorWeight * (1.f - Along));
        AddSlot(R.Door[bEntry ? 1 : 2], DoorWeight * Along);
    }
    if (Slots.IsEmpty()) AddSlot(R.Standard[0], 1.f);

    int32 Best = 0;
    float Total = 0.f;
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        if (Slots[Index].Weight > Slots[Best].Weight) Best = Index;
        Total += Slots[Index].Weight;
    }
    const FFrontRoomsRelayRig::FPose& Reference = R.Poses[Slots[Best].Pose];
    TArray<FVector, TInlineAllocator<40>> BlendedOffsets;
    BlendedOffsets.SetNumUninitialized(R.Bones.Num());
    for (int32 Bone = 0; Bone < R.Bones.Num(); ++Bone)
    {
        FVector Offset = FVector::ZeroVector;
        FQuat Rotation(0., 0., 0., 0.);
        for (const FSlot& Slot : Slots)
        {
            const FFrontRoomsRelayRig::FPose& Pose = R.Poses[Slot.Pose];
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
    if (Carried && Carried->HammerWeight > 0.f)
        RotateSubtree(R.ChestSubtree, FQuat(R.BindReport.ModelLeft, FMath::DegreesToRadians(Carried->HammerLean * Ease(Carried->HammerWeight))));
    for (int32 Bone = 0; Bone < R.Bones.Num(); ++Bone)
    {
        const int32 Parent = R.Bones[Bone].Parent;
        Positions[Bone] = Parent == INDEX_NONE ? BlendedOffsets[Bone] : Positions[Parent] + Deltas[Parent].RotateVector(BlendedOffsets[Bone]);
    }

    double TopCm = R.BindReport.ModelUp.Dot(Positions[R.Shrug] - R.BindReport.OriginCm);
    for (const int32 Index : R.TopMarkers)
        TopCm = FMath::Max(TopCm, R.BindReport.ModelUp.Dot(LocatorPosition(R.Locators[Index]) - R.BindReport.OriginCm));
    const double PinWeight = Smooth(.4f, .6f, LowWeight + StdWeight) * Room;
    const double PinCm = FMath::Clamp(SmoothHeightCm - 2.0 - TopCm, -12.0, 2.0) * PinWeight;
    for (int32 Bone = 0; Bone < R.Bones.Num(); ++Bone)
        if (R.UnderPelvis[Bone]) Positions[Bone] += R.BindReport.ModelUp * PinCm;
    ApplyCatch(Input, Hold);
    if (Carried && Carried->HammerWeight > 0.f) ApplyHammer(*Carried);
    if (Carried)
        for (int32 Index = 0; Index < 2; ++Index) TuckArm(Index, *Carried, Input.DeltaSeconds);
    ApplyGaitLegs(DeltaSeconds, bWalking, Input.bRunning, StepCm, DoorWeight, PinCm, Carried, Lead);
    return true;
}

void FFrontRoomsRelayPoser::WriteMeshPose(const FReferenceSkeleton& Skeleton, TArray<FTransform>& MeshPose,
    TArray<FTransform>& BoneSpace) const
{
    const FFrontRoomsRelayRig& R = *Rig;
    const auto& RefLocal = Skeleton.GetRefBonePose();
    MeshPose.SetNum(RefLocal.Num());
    BoneSpace.SetNum(RefLocal.Num());
    for (int32 Index = 0; Index < RefLocal.Num(); ++Index)
    {
        const int32 Source = R.MeshToSource[Index];
        const int32 Parent = Skeleton.GetParentIndex(Index);
        if (Source != INDEX_NONE)
        {
            const FQuat Rotation = (Deltas[Source] * R.RefComponent[Index].GetRotation()).GetNormalized();
            MeshPose[Index] = FTransform(Rotation, Positions[Source], R.RefComponent[Index].GetScale3D());
            BoneSpace[Index] = Parent == INDEX_NONE ? MeshPose[Index] : MeshPose[Index].GetRelativeTransform(MeshPose[Parent]);
        }
        else
        {
            MeshPose[Index] = Parent == INDEX_NONE ? RefLocal[Index] : RefLocal[Index] * MeshPose[Parent];
            BoneSpace[Index] = RefLocal[Index];
        }
    }
}

FVector FFrontRoomsRelayPoser::LocatorPosition(const FFrontRoomsRelayRig::FLocator& Locator) const
{
    return Positions[Locator.Bone] + Deltas[Locator.Bone].RotateVector(Locator.Offset);
}

bool FFrontRoomsRelayPoser::Locate(FName Name, FVector& Position, FVector& Direction) const
{
    const auto* Locator = Rig ? Rig->FindLocator(Name) : nullptr;
    if (!Locator) return false;
    Position = LocatorPosition(*Locator);
    Direction = Deltas[Locator->Bone].RotateVector(Locator->Direction);
    return true;
}

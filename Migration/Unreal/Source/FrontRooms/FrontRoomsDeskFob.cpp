#include "FrontRoomsDeskFob.h"

#include "Containers/Ticker.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsSurfaceBinding.h"

namespace FrontRoomsDeskFob
{
    namespace
    {
        bool UsesSimplifiedChinese()
        {
            // Only Simplified Chinese has authored KeyTagNo_A and KeyTagNo_S replacements in Unity.
            return FrontRoomsPhoneText::Language() == TEXT("zh-Hans");
        }

        UMaterialInterface* FindPrint(bool bChinese)
        {
            if (bChinese)
                if (auto* Print = LoadObject<UMaterialInterface>(nullptr,
                    TEXT("/Game/FrontRooms/RuntimeMaterials/Print/KeyTagNo/zh_Hans/M_Prop_KeyTagNo.M_Prop_KeyTagNo"),
                    nullptr, LOAD_NoWarn))
                    return Print;

            if (auto* Print = LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FrontRooms/RuntimeMaterials/Print/KeyTagNo/en/M_Prop_KeyTagNo.M_Prop_KeyTagNo"),
                nullptr, LOAD_NoWarn))
                return Print;

            return LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_KeyTagNo.M_Prop_KeyTagNo"), nullptr, LOAD_NoWarn);
        }

        void ApplyPrint(UStaticMeshComponent& Tag, int32 Slot, UMaterialInterface* Print)
        {
            if (!Print) return;
            auto* Instance = Cast<UMaterialInstanceDynamic>(Tag.GetMaterial(Slot));
            if (!Instance || Instance->Parent != Print)
            {
                Instance = UMaterialInstanceDynamic::Create(Print, &Tag);
                if (!Instance) return;
                Tag.SetMaterial(Slot, Instance);
            }
            Instance->SetVectorParameterValue(TagTransform, FLinearColor(1.f, 1.f, .9f, -.85f));
        }

        class FMountedTags
        {
        public:
            ~FMountedTags()
            {
                if (Handle.IsValid()) FTSTicker::RemoveTicker(Handle);
            }

            void Add(UStaticMeshComponent& Tag, int32 Slot)
            {
                const bool bNextChinese = UsesSimplifiedChinese();
                ApplyPrint(Tag, Slot, FrontRoomsSurfaceBinding::PrepareForDraw(FindPrint(bNextChinese)));
                Live.Add(&Tag, Slot);
                if (!Handle.IsValid())
                {
                    bChinese = bNextChinese;
                    Handle = FTSTicker::GetCoreTicker().AddTicker(
                        FTickerDelegate::CreateRaw(this, &FMountedTags::Update), .2f);
                }
            }

        private:
            bool Update(float)
            {
                for (auto Entry = Live.CreateIterator(); Entry; ++Entry)
                    if (!Entry.Key().IsValid()) Entry.RemoveCurrent();
                if (Live.IsEmpty())
                {
                    Handle.Reset();
                    return false;
                }

                const bool bNextChinese = UsesSimplifiedChinese();
                if (bNextChinese != bChinese)
                {
                    bChinese = bNextChinese;
                    auto* Print = FrontRoomsSurfaceBinding::PrepareForDraw(FindPrint(bChinese));
                    for (const auto& Entry : Live)
                        if (auto* Tag = Entry.Key.Get()) ApplyPrint(*Tag, Entry.Value, Print);
                }
                return true;
            }

            TMap<TWeakObjectPtr<UStaticMeshComponent>, int32> Live;
            FTSTicker::FDelegateHandle Handle;
            bool bChinese = false;
        };
    }

    void DressTag(UStaticMeshComponent& Tag)
    {
        int32 Slot = Tag.GetMaterialIndex(TEXT("Prop_KeyTagNo"));
        if (Slot == INDEX_NONE) Slot = Tag.GetMaterialIndex(TEXT("Prop_Paper"));
        if (Slot == INDEX_NONE) return;

        static FMountedTags Mounted;
        Mounted.Add(Tag, Slot);
    }
}

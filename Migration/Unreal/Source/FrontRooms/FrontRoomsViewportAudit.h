#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "UnrealClient.h"

namespace FrontRoomsViewportAudit
{
    // Holds a play-test stage for the real viewport's next presentation only
    // when a desktop audit output directory was explicitly requested.
    class FFrame
    {
    public:
        explicit FFrame(FIntPoint InSize = FIntPoint(1920, 1080)) : Size(InSize)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), Directory);
        }
        bool IsEnabled() const { return !Directory.IsEmpty(); }

        bool Ready(FAutomationTestBase& Test, const UGameViewportClient& Client,
            const TCHAR* Name, int32 Seed, uint32 SettleFrames = 2)
        {
            if (!IsEnabled()) return true;
            if (Stage != Name)
            {
                Stage = Name;
                Earliest = GFrameCounter + SettleFrames;
                Deadline = FPlatformTime::Seconds() + 12.;
                Path = FPaths::ConvertRelativePathToFull(Directory) / (Stage + TEXT(".png"));
                bRequested = bFinished = false;
            }
            if (bFinished) return true;
            if (FPlatformTime::Seconds() > Deadline)
                return Finish(Test, TEXT("timed out waiting for the screenshot file"));
            if (!Client.Viewport || GFrameCounter < Earliest) return false;

            auto& Files = IFileManager::Get();
            if (!bRequested)
            {
                if (Client.Viewport->GetSizeXY() != Size)
                    return Finish(Test, *FString::Printf(TEXT("requires an actual %d by %d game viewport"), Size.X, Size.Y));
                if (Files.FileExists(*Path))
                    return Finish(Test, TEXT("is already present in the supplied output directory"));
                if (!Files.MakeDirectory(*FPaths::GetPath(Path), true))
                    return Finish(Test, TEXT("output directory could not be created"));
                if (FScreenshotRequest::IsScreenshotRequested()) return false;
                FScreenshotRequest::RequestScreenshot(Path, true, false);
                bRequested = true;
                return false;
            }

            TUniquePtr<FArchive> Image(Files.CreateFileReader(*Path, FILEREAD_Silent));
            if (!Image || Image->TotalSize() < 24 || FScreenshotRequest::IsScreenshotRequested()) return false;
            uint8 Header[24];
            Image->Serialize(Header, sizeof(Header));
            if (Image->IsError()) return false;
            constexpr uint8 Png[] = {137, 80, 78, 71, 13, 10, 26, 10};
            const auto Word = [&Header](int32 I) {
                return (uint32(Header[I]) << 24) | (uint32(Header[I + 1]) << 16)
                    | (uint32(Header[I + 2]) << 8) | uint32(Header[I + 3]);
            };
            if (FMemory::Memcmp(Header, Png, sizeof(Png)) != 0 || Word(16) != uint32(Size.X) || Word(20) != uint32(Size.Y))
                return Finish(Test, TEXT("has a non-matching PNG header or dimensions"));
            bFinished = true;
            Test.AddInfo(FString::Printf(TEXT("Captured %dx%d %s, seed %d, live viewport, %s"), Size.X, Size.Y, *Stage, Seed, *Path));
            return true;
        }

    private:
        bool Finish(FAutomationTestBase& Test, const TCHAR* Failure)
        {
            bFinished = true;
            Test.AddError(FString::Printf(TEXT("Visual audit frame %s %s (%s)."), *Stage, Failure, *Path));
            return true;
        }

        const FIntPoint Size;
        FString Directory, Stage, Path;
        uint64 Earliest = 0;
        double Deadline = 0.0;
        bool bRequested = false, bFinished = false;
    };
}


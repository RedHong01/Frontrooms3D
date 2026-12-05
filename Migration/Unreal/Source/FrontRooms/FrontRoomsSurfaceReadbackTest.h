#pragma once

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsSurfaceBinding.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "RenderingThread.h"

namespace FrontRoomsSurfaceReadbackTest
{
    inline bool Prepare(FAutomationTestBase& Test, UMaterialInterface& Material)
    {
        FrontRoomsSurfaceBinding::PrepareForDraw(&Material);
        Material.SetForceMipLevelsToBeResident(false, false, 15.f, 0, true);
        TArray<UTexture*> Textures;
        Material.GetUsedTextures(Textures, {}, GMaxRHIShaderPlatform);
        for (UTexture* Texture : Textures)
        {
            if (auto* Image = Cast<UTexture2D>(Texture))
            {
                Image->BlockOnAnyAsyncBuild();
                Image->WaitForStreaming();
                if (!Test.TestFalse(*FString::Printf(TEXT("%s has its resolved texture resource"), *Image->GetName()),
                    Image->IsDefaultTexture()))
                    return false;
            }
        }
        FlushRenderingCommands();
        return true;
    }
}

#endif

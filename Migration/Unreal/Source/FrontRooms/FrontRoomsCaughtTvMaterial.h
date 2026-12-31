#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;

// The caught television's picture: one full-screen interface material. It lays the frame of the catch on the tube's swollen glass, where
// the stage's camera sees it, over the filmed room, and mixes that with the copy of the game's own frame.
namespace FrontRoomsCaughtTvMaterial
{
    // Textures. Copy: the game's own frame. Stage: the filmed room, linear. Picture: what the set shows, with mips. Before: the channel before
    // it. Words: ink on the glass, in its red.
    inline const FName Copy(TEXT("TvCopy")), Stage(TEXT("TvStage")), Picture(TEXT("TvPicture")), Before(TEXT("TvBefore")), Words(TEXT("TvWords"));

    // The camera in the glass's own axes, metres: x to the viewer's right, y up, z out of the glass, from the middle of its rim.
    inline const FName Eye(TEXT("TvEye")), RayX(TEXT("TvRayX")), RayY(TEXT("TvRayY")), RayZ(TEXT("TvRayZ"));
    inline const FName Open(TEXT("TvOpen"));       // half the bezel's opening, its plane before the rim; w the glass's middle over the floor
    inline const FName Lean(TEXT("TvLean"));       // the set's tilt toward the viewer: its cosine and sine

    // The tube: the source's own vectors (FrontRoomsCaughtTvGlass.shader), so that a warning drawn with the same ones can hand its look over.
    inline const FName GlassA(TEXT("TvGlassA")), GlassB(TEXT("TvGlassB")), GlassC(TEXT("TvGlassC")), GlassD(TEXT("TvGlassD")),
        GlassE(TEXT("TvGlassE")), GlassF(TEXT("TvGlassF")), GlassG(TEXT("TvGlassG"));
    inline const FName Snow[]{TEXT("TvSnowA"), TEXT("TvSnowB"), TEXT("TvSnowC"), TEXT("TvSnowD"), TEXT("TvSnowE"), TEXT("TvSnowF"), TEXT("TvSnowG")};
    inline const FName BackA(TEXT("TvBackA")), BackB(TEXT("TvBackB")), BackC(TEXT("TvBackC"));

    // x from the copy to the stage, y how much of its colour that shows, z thirtieths of a second for the dither, w the stage's scale.
    inline const FName Screen(TEXT("TvScreen"));
    // How much of it there is: it gives way to the game's own picture at the end of the way back.
    inline const FName Seen(TEXT("TvSeen"));

    const TCHAR* Path();
    UMaterialInterface* Load();
#if WITH_EDITOR
    bool Generate();
#endif
}

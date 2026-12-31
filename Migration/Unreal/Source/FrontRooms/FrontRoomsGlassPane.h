#pragma once

#include "CoreMinimal.h"

namespace UE::Geometry { class FDynamicMesh3; }

// A pane drawn by the shared glass material (Shaders/FrontRoomsGlass.ush) needs to know where it ends: its cut edges are green,
// dust lies along its foot, and hands leave marks at one height. An intact window reads that from its scaled cube. Meshes that
// hold several panes, or the pieces of a broken one, carry it in their texture coordinates:
//   0 half size, 1 metres from the pane's centre (along, up), 2 the pane's random keys, 3 the centre's height above its floor
//   and what the face is.
namespace FrontRoomsGlassPane
{
    enum class EFace : uint8 { Sheet = 0, Fracture = 1, Crushed = 2, Edge = 3 };

    // The marker for coordinate 3; FR_GLASS_FRAMED and its steps in the shader. The panes of a merged mesh face their own way,
    // the pieces of a window turn with their object.
    constexpr float FaceCode(EFace Face, bool bMerged, bool bGuard)
    {
        return 512.f + 64.f * static_cast<float>(Face) + (bGuard ? 32.f : 0.f) + (bMerged ? 16.f : 0.f);
    }

    // Writes the frame of every separate pane that uses this material slot. A guard's 12 mm glass takes the original's guard
    // values. FloorBelowPane is what lies between the pane's foot and the floor it stands on, in centimetres.
    void Frame(UE::Geometry::FDynamicMesh3& Mesh, int32 GlassSlot, double FloorBelowPane = 2.5);
}

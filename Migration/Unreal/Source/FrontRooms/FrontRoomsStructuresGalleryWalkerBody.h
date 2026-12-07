#pragma once

class AFrontRoomsSliceCharacter;
class UInputComponent;

namespace FrontRoomsStructuresGalleryWalkerBody
{
    void Bind(UInputComponent& Input,AFrontRoomsSliceCharacter& Walker);
    void Restore(AFrontRoomsSliceCharacter& Walker);
}

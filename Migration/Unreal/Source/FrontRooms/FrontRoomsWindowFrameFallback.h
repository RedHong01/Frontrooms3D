#pragma once

class UObject;
class UMaterialInterface;
class UStaticMesh;

UStaticMesh* BuildFrontRoomsWindowFrameFallback(UObject* Outer, bool bOffice,
    UMaterialInterface* FrameMaterial, UMaterialInterface* GlazingMaterial);

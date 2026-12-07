#pragma once

#include "FrontRoomsRunLightLeavesSide.h"

class AFrontRoomsRecedingRun;
class AFrontRoomsRunStudyMode;
class UStaticMeshComponent;

class FFrontRoomsRunLivingSideTrial final
{
public:
    bool Build(AFrontRoomsRunStudyMode& Mode,AFrontRoomsRecedingRun& Mechanism,UStaticMesh& UnitCube,
        TConstArrayView<UPrimitiveComponent*> Stock,TConstArrayView<UPrimitiveComponent*> Cove);
    void Tick(AFrontRoomsRecedingRun& Mechanism,float DeltaSeconds,bool bReduced);
    void Reset();
    bool Hides(const UPrimitiveComponent& Part) const;
    bool IsActive() const { return bActive; }
    const auto& GetLayout() const { return Layout; }
    const auto& GetFrame() const { return Frame; }

#if WITH_DEV_AUTOMATION_TESTS
    bool IsSeesActiveForTest() const { return bActive && bSees; }
    auto ReadBrickForTest(int32 Index) const { return Scene.ReadBrickForTest(Index); }
#endif

private:
    bool Arm(AFrontRoomsRecedingRun& Mechanism);
    void Exit();
    FrontRoomsRunLightLeavesSide::FState Scene;
    FrontRoomsRunLightLeavesSide::FLayoutStats Layout;
    FrontRoomsRunLightLeavesSide::FRenderStats Frame;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> Finishes,Coves;
    TOptional<frontrooms::migration::run_recede::light_leaves::Point> PreviousFeet;
    double TreatmentEpoch=0.;
    bool bReady=false,bActive=false,bSees=false;
};

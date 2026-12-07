#include "FrontRoomsRunD9.h"

#include "Components/PrimitiveComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FrontRoomsRunD9
{
    using frontrooms::migration::run_d9::Receiver;

    bool PrototypeEnabled()
    {
        static const bool bOptIn = FParse::Param(FCommandLine::Get(),TEXT("FrontRoomsRunD9"));
        if (!bOptIn) return false;
        const auto* Mode = IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.CustomDepth"));
        return Mode && Mode->GetValueOnGameThread() == 3;
    }

    void Mark(UPrimitiveComponent& Primitive, Receiver Class)
    {
        if (Class == Receiver::None || !PrototypeEnabled()) return;
        Primitive.SetCustomDepthStencilValue(static_cast<int32>(Class));
        Primitive.SetRenderCustomDepth(true);
    }
}

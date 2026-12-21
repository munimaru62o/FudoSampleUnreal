// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleDebugViewSetup.h"

// The Fudo plugin's debug module is left out of shipping builds
#if !UE_BUILD_SHIPPING
    #include "FudoDebugSubsystem.h"
#endif

void AFudoSampleDebugViewSetup::BeginPlay()
{
    Super::BeginPlay();

#if !UE_BUILD_SHIPPING
    // Set even when false, since the editor keeps the values of the last play
    UFudoDebugSubsystem::SetShowTerrain(bShowTerrain);
    UFudoDebugSubsystem::SetShowWater(bShowWater);
    UFudoDebugSubsystem::SetShowWaterFlow(bShowWaterFlow);
    UFudoDebugSubsystem::SetShowWind(bShowWind);
#endif
}

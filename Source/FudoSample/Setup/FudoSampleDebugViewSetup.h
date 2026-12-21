// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"

#include "FudoSampleDebugViewSetup.generated.h"

/**
 * @class AFudoSampleDebugViewSetup
 * @brief Turns the debug views of Fudo on or off when play begins, and nothing else.
 *
 * Place one in each level that should choose what is shown. Where it is placed does not matter.
 * Without one, the debug views stay as they were, which is off when the game or the editor starts.
 * It does nothing in a shipping build.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleDebugViewSetup : public AInfo
{
    GENERATED_BODY()

  protected:
    virtual void BeginPlay() override;

  private:
    /** Whether to show the terrain as cubes (UFudoDebugSubsystem::SetShowTerrain). */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    bool bShowTerrain = true;

    /** Whether to show the water as blue boxes (UFudoDebugSubsystem::SetShowWater). */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    bool bShowWater = true;

    /** Whether to show the flow of the water as arrows colored by speed (UFudoDebugSubsystem::SetShowWaterFlow). */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    bool bShowWaterFlow = false;

    /** Whether to show the wind as arrows colored by speed (UFudoDebugSubsystem::SetShowWind). */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    bool bShowWind = false;
};

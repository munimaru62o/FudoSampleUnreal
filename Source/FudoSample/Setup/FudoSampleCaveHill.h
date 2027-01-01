// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleCaveHill.generated.h"

class UBoxComponent;

/**
 * @class AFudoSampleCaveHill
 * @brief Builds the ground of L_FudoCave when play begins: a hill beside a river, with a wide cave that ends just before the river.
 *
 * Place one in a level, in the middle of the ground. The box shows where the ground will be, and its size is fixed (FudoSampleCaveShape).
 * The ground is calculated from formulas, so it has no mesh in the level. AFudoSampleTerrainSurface draws it.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleCaveHill : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleCaveHill();

  protected:
    virtual void BeginPlay() override;

  private:
    /** Where the ground will be. Not drawn in game and without collision. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> GroundBox;

    /** The material inside the ground: an ID in the materials table (1 is stone in the sample's table). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "1", ClampMax = "65535"))
    int32 RockMaterialId = 1;

    /** The material at the top of the ground: an ID in the materials table (2 is soil in the sample's table). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "1", ClampMax = "65535"))
    int32 TopMaterialId = 2;

    /** How deep the material at the top reaches. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0", Units = "Centimeters"))
    double TopDepth = 100.0;
};

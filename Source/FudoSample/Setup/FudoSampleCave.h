// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleCave.generated.h"

class FFudoSampleCaveShape;
class UBoxComponent;
class UFudoTerrain;
class UFudoWater;
class UFudoWaterSourceComponent;
class UPointLightComponent;

/**
 * @class AFudoSampleCave
 * @brief Builds the cave of L_FudoCave from a seed when play begins (FFudoSampleCaveShape), with its water and its lights.
 *
 * Place one in a level, at a multiple of the size of the terrain cells. The box shows where the rock will be, and its size is fixed.
 * The cave is calculated, so it has no mesh in the level. AFudoSampleTerrainSurface draws it.
 *
 * - The bowls of the rooms are full of water from the start, except in the last room, whose lake fills during play.
 * - A spring in the first room keeps the water running.
 * - A light in each room, and one in each tunnel that the water runs through.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleCave : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleCave();

  public:
    /** Moves the spring and the lights to where the seed puts the rooms. */
    virtual void OnConstruction(const FTransform& Transform) override;

  protected:
    virtual void BeginPlay() override;

  private:
    /** Queues the edits that fill a column of cells from minCell up. fills has the fill of each cell. */
    void FillColumn(UFudoTerrain& terrain, const FIntVector& minCell, TConstArrayView<float> fills) const;

    /**
     * Queues the water of the bowls that a column of cells is in.
     *
     * @param place The center of the column, relative to the actor.
     */
    void FillBowls(const FFudoSampleCaveShape& shape, UFudoWater& water, const FVector2D& place, TConstArrayView<float> fills) const;

  private:
    /** Where the rock will be. Not drawn in game and without collision. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> RockBox;

    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UFudoWaterSourceComponent> Spring;

    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TArray<TObjectPtr<UPointLightComponent>> Lights;

    /** Another seed gives another cave. */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    int32 Seed = 1;

    /** An ID in the materials table (1 is stone in the sample's table). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "1", ClampMax = "65535"))
    int32 RockMaterialId = 1;

    /** How bright the lights make the walls (lux). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0"))
    float WallBrightness = 0.5f;
};

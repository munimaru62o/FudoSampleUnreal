// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleWaterSurface.generated.h"

class UBoxComponent;
class UFudoLowerWaterSurfaceComponent;
class UFudoWaterParametersComponent;
class UProceduralMeshComponent;

/**
 * @class AFudoSampleWaterSurface
 * @brief Draws the water of the level as a surface, with a material that reads the water through UFudoWaterParametersComponent.
 *
 * Place one in a level with an AFudoWaterArea. Where it is placed does not matter:
 * when play begins, it moves to the area of the water and makes a flat mesh over it, with one vertex for each column.
 * The material (M_FudoSampleWater) lifts each vertex to the water level, hides where it is dry, and shows how fast the water flows,
 * with the functions of /Plugin/Fudo/FudoWater.ush.
 *
 * This is how a game draws the water itself: Fudo only gives the water to the material (UFudoWaterParametersComponent),
 * and the mesh and how the water looks are the game's.
 * The mesh is the water on top of the ground. A UFudoLowerWaterSurfaceComponent with the same material draws the water under bridges and in tunnels.
 * The console variable FudoSample.ShowWaterSurface hides the actor, and so both, while it is 0, e.g. to see only the debug view of the water.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleWaterSurface : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleWaterSurface();

  public:
    virtual void PostInitializeComponents() override;
    virtual void Tick(float DeltaSeconds) override;

  protected:
    virtual void BeginPlay() override;

  private:
    /**
     * Where the surface can be, which is also the bounds of the mesh (Surface uses it).
     * The mesh is flat and the material moves its vertices up and down, so the mesh's own bounds would not cover the water,
     * and the water would disappear when only its flat place is out of view.
     */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> DrawBounds;

    /** The mesh of the surface. Its material is set on it (M_FudoSampleWater by default). */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UProceduralMeshComponent> Surface;

    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UFudoWaterParametersComponent> WaterParameters;

    /** Draws the water under bridges and in tunnels. It gets the material of Surface when play begins. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UFudoLowerWaterSurfaceComponent> LowerSurface;
};

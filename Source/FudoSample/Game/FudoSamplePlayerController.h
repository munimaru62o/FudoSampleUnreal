// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "FudoSamplePlayerController.generated.h"

class UFudoTerrain;

/**
 * @class AFudoSamplePlayerController
 * @brief Edits the Fudo world where the camera looks: the left mouse button digs, the right one places a material, and F adds water.
 *
 * The cell is picked with UFudoTerrain::Trace, along the view up to TraceDistance.
 * Digging empties the first filled cell, and placing fills the cell in front of it.
 * Water is added on the column of the first filled cell while F is held, if the level has water there.
 * Outside shipping builds, the picked cell is outlined every frame, unless the console variable FudoSample.ShowEditOutline is 0.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSamplePlayerController : public APlayerController
{
    GENERATED_BODY()

  public:
    AFudoSamplePlayerController();

  public:
    virtual void Tick(float DeltaSeconds) override;

  protected:
    virtual void SetupInputComponent() override;

  private:
    void Dig();
    void Place();

    /** Adds the water of one frame where the camera looks. */
    void AddWater(float deltaSeconds);

    /** The terrain of this controller's world, or null if there is no Fudo world. */
    UFudoTerrain* FindTerrain() const;

    /** Picks the cell the camera looks at. Returns false if no filled cell is within TraceDistance. */
    bool TraceView(const UFudoTerrain& terrain, FIntVector& outHitCell, FIntVector& outCellBefore) const;

  private:
    /** How far from the camera cells can be picked, in centimeters. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0"))
    double TraceDistance = 5000.0;

    /** The material that the right mouse button places: an ID in the materials table (1 is stone in the sample's table). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0", ClampMax = "65535"))
    int32 PlaceMaterialId = 1;

    /** How much water is added while F is held, in cubic meters per second. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0"))
    float AddedCubicMetersPerSecond = 5.0f;
};

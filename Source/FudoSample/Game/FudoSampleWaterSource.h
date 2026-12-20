// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleWaterSource.generated.h"

class UBoxComponent;

/**
 * @class AFudoSampleWaterSource
 * @brief A spring: adds water at every step over the columns inside its box, while it exists.
 *
 * When play begins, it places a source with UFudoWater::AddSource, owned by this actor,
 * so the source is removed when the actor is destroyed. Moving or resizing the actor during play does not move the source.
 * The box is taken as the box around it in the world, so a rotated box covers a little more.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleWaterSource : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleWaterSource();

  protected:
    virtual void BeginPlay() override;

  private:
    /** The columns whose centers are inside this box (seen from above) get the water. Inside the area of the water. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> Area;

    /** How much water it adds (cubic meters per second). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0.001"))
    float CubicMetersPerSecond = 1.0f;
};

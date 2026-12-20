// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleWaterDrain.generated.h"

class UBoxComponent;

/**
 * @class AFudoSampleWaterDrain
 * @brief A drain: removes all the water on the columns inside its box at every step, while it exists (e.g. at the foot of a river).
 *
 * When play begins, it places a drain with UFudoWater::AddDrain, owned by this actor,
 * so the drain is removed when the actor is destroyed. Moving or resizing the actor during play does not move the drain.
 * The box is taken as the box around it in the world, so a rotated box covers a little more.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleWaterDrain : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleWaterDrain();

  protected:
    virtual void BeginPlay() override;

  private:
    /** The columns whose centers are inside this box (seen from above) are emptied. Inside the area of the water. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> Area;
};

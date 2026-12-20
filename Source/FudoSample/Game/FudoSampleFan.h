// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleFan.generated.h"

class UArrowComponent;
class UBoxComponent;

/**
 * @class AFudoSampleFan
 * @brief A fan: pulls the wind inside its box along the actor's forward direction, while it exists.
 *
 * When play begins, it places a force with UFudoWind::AddForce, owned by this actor,
 * so the force is removed when the actor is destroyed. Moving, turning or resizing the actor during play does not change the fan.
 * The box is taken as the box around it in the world, so a rotated box covers a little more.
 * The wind cells are large (UFudoSettings::WindCellSize), so make the box at least one cell across.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleFan : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleFan();

  protected:
    virtual void BeginPlay() override;

  private:
    /** The wind cells whose centers are inside this box are pulled. Inside the area of the wind. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> Area;

    /** Shows which way the fan blows (the actor's forward direction). */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UArrowComponent> Direction;

    /** The speed the fan pulls the wind toward (cm/s). The wind stays slower where the air cannot flow freely. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0.0"))
    float Speed = 500.0f;

    /** How fast the fan pulls the wind toward Speed (1/s): at 2, the gap shrinks to about 37% in 0.5 seconds. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0.01"))
    float Rate = 2.0f;
};

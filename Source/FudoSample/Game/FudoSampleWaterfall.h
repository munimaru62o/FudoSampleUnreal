// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleWaterfall.generated.h"

class UFudoWater;
class UProceduralMeshComponent;

/**
 * @class AFudoSampleWaterfall
 * @brief Draws water that falls over an edge of the terrain, as a curved sheet from the edge to the water below.
 *
 * Fudo does not calculate water in the air: what flows over an edge is at once on the ground below.
 * So this only draws the gap. It reads the water above and below the edge in every frame,
 * and the sheet is thinner where less water flows, and gone where none does.
 *
 * Place one on the edge, in the middle of where the water flows over it and at the height of the ground there,
 * with its X axis pointing the way that the water falls.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleWaterfall : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleWaterfall();

  public:
    virtual void Tick(float DeltaSeconds) override;

  private:
    /** Makes the vertices of the sheet again from the water above and below the edge. */
    void MakeVertices(const UFudoWater& water);

  private:
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UProceduralMeshComponent> Sheet;

    /** How wide the sheet can be along the edge. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "50", Units = "Centimeters"))
    double Width = 250.0;

    // The vertices of the sheet, kept so their memory is used again in every frame
    TArray<FVector> Vertices;
    TArray<FVector> Normals;
    /** How far along the edge (m), and how long the water has been falling (s), for the material to move its pattern with the water. */
    TArray<FVector2D> UVs;
    /** Alpha is how much water there is. */
    TArray<FLinearColor> Colors;
};

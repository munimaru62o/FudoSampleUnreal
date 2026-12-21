// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "FudoSampleTerrainBox.generated.h"

class UBoxComponent;
class UFudoTerrain;

/**
 * @class AFudoSampleTerrainBox
 * @brief Fills the terrain cells inside its box with a material when play begins, up to the top of the box or to a slope.
 *
 * Place one in a level, then move and scale its box in the viewport to choose the cells.
 * The cells whose centers are inside the box are filled, from their bottoms up to the top of the box,
 * so a cell that the top of the box cuts through is filled only partly (UFudoTerrain::EnqueueFillBox with a Fill below 1).
 * The box is treated as not rotated, since cells are aligned with the axes.
 *
 * With TopDrop, the top slopes along X and Y, e.g. for the bed of a river. Its highest point is at the top of the box.
 * Each column of cells is filled up to the slope at its center, so the slope is made of flat steps one cell wide,
 * as high apart as the slope falls over one cell.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleTerrainBox : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleTerrainBox();

  protected:
    virtual void BeginPlay() override;

  private:
    /**
     * Queues the edits that fill the columns of cells from min to max (both included) up to top (cm).
     * Cells whose bottoms are at or above top are left as they are.
     */
    void FillColumns(UFudoTerrain& terrain, const FIntVector& min, const FIntVector& max, double top) const;

  private:
    /** The cells to fill. Not drawn in game and without collision. */
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UBoxComponent> FillBox;

    /** The material to fill the box with: an ID in the materials table (1 is stone in the sample's table). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0", ClampMax = "65535"))
    int32 FillMaterialId = 1;

    /**
     * How much lower the top is at the side of the box toward +X (X) and toward +Y (Y)
     * than at its sides toward -X and -Y (cm). (0, 0) for a flat top.
     * Negative values make it rise toward + instead. The highest point is at the top of the box, and the top never goes below the box.
     */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (Units = "Centimeters"))
    FVector2D TopDrop = FVector2D::ZeroVector;
};

// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "FudoSamplePlayerController.generated.h"

class UFudoTerrain;

/**
 * @class AFudoSamplePlayerController
 * @brief Edits the Fudo world where the camera looks: the left mouse button digs or places a material, and F adds water.
 *
 * The cell is picked with UFudoTerrain::Trace, along the view up to TraceDistance.
 * The left mouse button edits a cube of cells (the brush), and the right one switches what it does:
 * - Dig empties the cube centered on the first filled cell.
 * - Place fills the cube that sits on the face of that cell the view entered through, so it does not reach into what was hit.
 * The keys 1, 2 and 3 choose the size of the cube (BrushSizes).
 * Water is added on the column of the first filled cell while F is held, if the level has water there.
 * Outside shipping builds, the cube is outlined every frame (yellow to dig, cyan to place), and the mode is shown on the screen,
 * unless the console variable FudoSample.ShowEditOutline is 0.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSamplePlayerController : public APlayerController
{
    GENERATED_BODY()

  private:
    /** What the left mouse button does to the brush's cells. */
    enum class EEditMode : uint8
    {
        Dig,
        Place,
    };

  public:
    AFudoSamplePlayerController();

  public:
    virtual void Tick(float DeltaSeconds) override;

  protected:
    virtual void SetupInputComponent() override;

  private:
    /** Digs or places at the brush's cells, by EditMode. */
    void Edit();

    /** Switches EditMode between digging and placing. */
    void SwitchEditMode();

    /** Chooses the brush of a key of GetBrushKeys. */
    void SelectBrush(FKey key);

    /**
     * The cells of the brush, from outMin to outMax (both included): centered on hitCell to dig,
     * or on the face toward cellBefore to place.
     * cellBefore is the cell next to hitCell that the view came from, as UFudoTerrain::Trace gives it.
     * Returns false if there is no face to place on, when the camera is inside a filled cell.
     */
    bool GetBrushCells(const FIntVector& hitCell, const FIntVector& cellBefore, FIntVector& outMin, FIntVector& outMax) const;

    /** Half the cells of the brush along each axis, not counting the middle one. */
    int32 GetBrushReach() const;

    /** Adds the water of one frame where the camera looks. */
    void AddWater(float deltaSeconds);

    /** The terrain of this controller's world, or null if there is no Fudo world. */
    UFudoTerrain* FindTerrain() const;

    /** Picks the cell the camera looks at. Returns false if no filled cell is within TraceDistance. */
    bool TraceView(const UFudoTerrain& terrain, FIntVector& outHitCell, FIntVector& outCellBefore) const;

  private:
    /** The keys that choose the brushes, the first key for the first of BrushSizes. */
    static const TArray<FKey>& GetBrushKeys();

  private:
    /** How far from the camera cells can be picked, in centimeters. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0"))
    double TraceDistance = 1500.0;

    /** The material that is placed: an ID in the materials table (1 is stone in the sample's table). */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0", ClampMax = "65535"))
    int32 PlaceMaterialId = 1;

    /** How much water is added while F is held, in cubic meters per second. */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "0"))
    float AddedCubicMetersPerSecond = 5.0f;

    /**
     * The edge of the cube that the keys 1, 2 and 3 choose, in cells.
     * Odd, so the picked cell is in the middle (an even size is taken as the odd size below it).
     */
    UPROPERTY(EditAnywhere, Category = "Fudo", meta = (ClampMin = "1"))
    TArray<int32> BrushSizes = { 1, 3, 5 };

    /** The index in BrushSizes of the brush in use. */
    int32 BrushIndex = 0;

    EEditMode EditMode = EEditMode::Dig;
};

// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSamplePlayerController.h"

#include "Components/InputComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Grid/FudoGridLibrary.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "World/FudoTerrain.h"
#include "World/FudoWater.h"
#include "World/FudoWorldSubsystem.h"

namespace
{
TAutoConsoleVariable<bool> CVarShowEditOutline{
    TEXT("FudoSample.ShowEditOutline"),
    true,
    TEXT("Outlines the terrain cells that the left mouse button edits, and shows whether it digs or places (1 to show, 0 to hide)."),
    ECVF_Default,
};
} // namespace

AFudoSamplePlayerController::AFudoSamplePlayerController()
{
    // Ticks to add water while the key is held, and to outline the picked cell
    PrimaryActorTick.bCanEverTick = true;
}

void AFudoSamplePlayerController::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (IsInputKeyDown(EKeys::F))
    {
        AddWater(DeltaSeconds);
    }

#if ENABLE_DRAW_DEBUG
    if (!CVarShowEditOutline.GetValueOnGameThread())
    {
        return;
    }
    if (GEngine != nullptr)
    {
        // A fixed key, so the message of each frame replaces the last one instead of piling up
        constexpr uint64 EditModeMessageKey = 0x46756430;
        const int32 size = GetBrushReach() * 2 + 1;
        GEngine->AddOnScreenDebugMessage(EditModeMessageKey,
            0.0f,
            EditMode == EEditMode::Dig ? FColor::Yellow : FColor::Cyan,
            FString::Printf(TEXT("%s %dx%dx%d (right click to switch, 1/2/3 for the size)"),
                EditMode == EEditMode::Dig ? TEXT("Dig") : TEXT("Place"),
                size,
                size,
                size));
    }
    const UFudoTerrain* terrain = FindTerrain();
    FIntVector hitCell;
    FIntVector cellBefore;
    FIntVector min;
    FIntVector max;
    if (terrain != nullptr && TraceView(*terrain, hitCell, cellBefore) && GetBrushCells(hitCell, cellBefore, min, max))
    {
        const FFudoGridSpace space = terrain->GetSpace();
        const FVector center = (UFudoGridLibrary::CellToLocation(space, min) + UFudoGridLibrary::CellToLocation(space, max)) / 2.0;
        const double halfSize = UFudoGridLibrary::GetCellSize(space) * (max.X - min.X + 1) / 2.0;
        // Slightly larger than the cells, so the outline is not hidden inside the cubes of the terrain view
        constexpr double OutlineScale = 1.02;
        DrawDebugBox(GetWorld(), center, FVector(halfSize * OutlineScale), EditMode == EEditMode::Dig ? FColor::Yellow : FColor::Cyan);
    }
#endif
}

void AFudoSamplePlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();

    // Keys bound in code, so the sample needs no input assets
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AFudoSamplePlayerController::Edit);
    InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AFudoSamplePlayerController::SwitchEditMode);
    for (const FKey& key : GetBrushKeys())
    {
        InputComponent->BindKey(key, IE_Pressed, this, &AFudoSamplePlayerController::SelectBrush);
    }
}

void AFudoSamplePlayerController::Edit()
{
    UFudoTerrain* terrain = FindTerrain();
    FIntVector hitCell;
    FIntVector cellBefore;
    FIntVector min;
    FIntVector max;
    if (terrain != nullptr && TraceView(*terrain, hitCell, cellBefore) && GetBrushCells(hitCell, cellBefore, min, max))
    {
        terrain->EnqueueFillBox(min, max, EditMode == EEditMode::Dig ? UFudoTerrain::EmptyMaterialId : PlaceMaterialId);
    }
}

void AFudoSamplePlayerController::SwitchEditMode()
{
    EditMode = EditMode == EEditMode::Dig ? EEditMode::Place : EEditMode::Dig;
}

void AFudoSamplePlayerController::SelectBrush(FKey key)
{
    const int32 index = GetBrushKeys().IndexOfByKey(key);
    if (BrushSizes.IsValidIndex(index))
    {
        BrushIndex = index;
    }
}

bool AFudoSamplePlayerController::GetBrushCells(const FIntVector& hitCell, const FIntVector& cellBefore, FIntVector& outMin, FIntVector& outMax) const
{
    const int32 reach = GetBrushReach();
    FIntVector center = hitCell;
    if (EditMode == EEditMode::Place)
    {
        // The cell before is the hit cell itself when the camera is inside a filled cell, and then there is no face
        if (cellBefore == hitCell)
        {
            return false;
        }
        // Moved from the cell before by the reach, away from the hit cell, so the side of the cube is on the face
        center = cellBefore + (cellBefore - hitCell) * reach;
    }
    outMin = center - FIntVector(reach);
    outMax = center + FIntVector(reach);
    return true;
}

int32 AFudoSamplePlayerController::GetBrushReach() const
{
    const int32 size = BrushSizes.IsValidIndex(BrushIndex) ? BrushSizes[BrushIndex] : 1;
    return (FMath::Max(size, 1) - 1) / 2;
}

void AFudoSamplePlayerController::AddWater(float deltaSeconds)
{
    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    UFudoWater* water = subsystem != nullptr ? subsystem->GetWater() : nullptr;
    const UFudoTerrain* terrain = FindTerrain();
    const float volume = AddedCubicMetersPerSecond * deltaSeconds;
    FIntVector hitCell;
    FIntVector cellBefore;
    if (water == nullptr || terrain == nullptr || volume <= 0.0f || !TraceView(*terrain, hitCell, cellBefore))
    {
        return;
    }
    const FVector location = UFudoGridLibrary::CellToLocation(terrain->GetSpace(), hitCell);
    // Checked first, since adding water outside the area would log an error in every frame
    if (water->IsInArea(location))
    {
        water->EnqueueAdd(location, volume);
    }
}

UFudoTerrain* AFudoSamplePlayerController::FindTerrain() const
{
    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    return subsystem != nullptr ? subsystem->GetTerrain() : nullptr;
}

const TArray<FKey>& AFudoSamplePlayerController::GetBrushKeys()
{
    // In a function, so it is made after the keys of EKeys, which are statics of another module
    static const TArray<FKey> keys{ EKeys::One, EKeys::Two, EKeys::Three };
    return keys;
}

bool AFudoSamplePlayerController::TraceView(const UFudoTerrain& terrain, FIntVector& outHitCell, FIntVector& outCellBefore) const
{
    FVector location;
    FRotator rotation;
    GetPlayerViewPoint(location, rotation);
    return terrain.Trace(location, location + rotation.Vector() * TraceDistance, outHitCell, outCellBefore);
}

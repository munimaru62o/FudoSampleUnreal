// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSamplePlayerController.h"

#include "Components/InputComponent.h"
#include "DrawDebugHelpers.h"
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
    TEXT("Outlines the terrain cell that the camera looks at, which the mouse buttons edit (1 to show, 0 to hide)."),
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
    const UFudoTerrain* terrain = CVarShowEditOutline.GetValueOnGameThread() ? FindTerrain() : nullptr;
    FIntVector hitCell;
    FIntVector cellBefore;
    if (terrain != nullptr && TraceView(*terrain, hitCell, cellBefore))
    {
        const FFudoGridSpace space = terrain->GetSpace();
        const double halfCell = UFudoGridLibrary::GetCellSize(space) / 2.0;
        // Slightly larger than the cell, so the outline is not hidden inside the cube of the terrain view
        constexpr double OutlineScale = 1.02;
        DrawDebugBox(GetWorld(), UFudoGridLibrary::CellToLocation(space, hitCell), FVector(halfCell * OutlineScale), FColor::Yellow);
    }
#endif
}

void AFudoSamplePlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();

    // Keys bound in code, so the sample needs no input assets
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AFudoSamplePlayerController::Dig);
    InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &AFudoSamplePlayerController::Place);
}

void AFudoSamplePlayerController::Dig()
{
    UFudoTerrain* terrain = FindTerrain();
    FIntVector hitCell;
    FIntVector cellBefore;
    if (terrain != nullptr && TraceView(*terrain, hitCell, cellBefore))
    {
        terrain->EnqueueSetMaterial(hitCell, UFudoTerrain::EmptyMaterialId);
    }
}

void AFudoSamplePlayerController::Place()
{
    UFudoTerrain* terrain = FindTerrain();
    FIntVector hitCell;
    FIntVector cellBefore;
    // The cell before is the hit cell itself when the camera is inside a filled cell, and then nothing is placed
    if (terrain != nullptr && TraceView(*terrain, hitCell, cellBefore) && cellBefore != hitCell)
    {
        terrain->EnqueueSetMaterial(cellBefore, PlaceMaterialId);
    }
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

bool AFudoSamplePlayerController::TraceView(const UFudoTerrain& terrain, FIntVector& outHitCell, FIntVector& outCellBefore) const
{
    FVector location;
    FRotator rotation;
    GetPlayerViewPoint(location, rotation);
    return terrain.Trace(location, location + rotation.Vector() * TraceDistance, outHitCell, outCellBefore);
}

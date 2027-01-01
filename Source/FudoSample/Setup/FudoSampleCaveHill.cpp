// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleCaveHill.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "FudoSampleLog.h"
#include "Grid/FudoGridLibrary.h"
#include "Setup/FudoSampleCaveShape.h"
#include "Setup/FudoSampleTerrainColumns.h"
#include "World/FudoTerrain.h"
#include "World/FudoWorldSubsystem.h"

AFudoSampleCaveHill::AFudoSampleCaveHill()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    constexpr double HalfHeight = (FudoSampleCaveShape::Top - FudoSampleCaveShape::Bottom) / 2.0;
    GroundBox = CreateDefaultSubobject<UBoxComponent>(TEXT("GroundBox"));
    GroundBox->SetupAttachment(RootComponent);
    GroundBox->SetRelativeLocation(FVector(0.0, 0.0, FudoSampleCaveShape::Bottom + HalfHeight));
    GroundBox->SetBoxExtent(FVector(FudoSampleCaveShape::HalfSize, HalfHeight));
    GroundBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFudoSampleCaveHill::BeginPlay()
{
    Super::BeginPlay();

    // The Fudo world is created before the actors begin play
    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    UFudoTerrain* terrain = subsystem != nullptr ? subsystem->GetTerrain() : nullptr;
    if (terrain == nullptr)
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: there is no Fudo world to fill"), *GetName());
        return;
    }

    const FVector origin = GetActorLocation();
    const FFudoGridSpace space = terrain->GetSpace();
    const FVector min(-FudoSampleCaveShape::HalfSize, FudoSampleCaveShape::Bottom);
    const FVector max(FudoSampleCaveShape::HalfSize, FudoSampleCaveShape::Top);
    FIntVector minCell;
    FIntVector maxCell;
    if (!UFudoGridLibrary::BoxToCells(space, FBox(origin + min, origin + max), minCell, maxCell))
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: the terrain cells are too large for the ground"), *GetName());
        return;
    }
    for (int32 y = minCell.Y; y <= maxCell.Y; ++y)
    {
        for (int32 x = minCell.X; x <= maxCell.X; ++x)
        {
            const FIntVector bottom(x, y, minCell.Z);
            const FVector center = UFudoGridLibrary::CellToLocation(space, bottom) - origin;
            const FFudoSampleCaveColumn column = FudoSampleCaveShape::GetColumn(FVector2D(center));

            // --- Ground ---
            // The top first, then the rock over its lower part
            FudoSampleTerrainColumns::FillUpTo(*terrain, bottom, FIntVector(x, y, maxCell.Z), origin.Z + column.GroundTop, TopMaterialId);
            const auto getCellZ = [&](double height) {
                FIntVector cell = bottom;
                UFudoGridLibrary::LocationToCell(space, origin + FVector(center.X, center.Y, height), cell);
                return cell.Z;
            };
            // The cell under the one that the rock ends in, so all of them are full
            if (const int32 rockTopZ = getCellZ(column.GroundTop - TopDepth) - 1; rockTopZ >= bottom.Z)
            {
                terrain->EnqueueFillBox(bottom, FIntVector(x, y, rockTopZ), RockMaterialId);
            }

            // --- Cave ---
            if (!column.HasCave())
            {
                continue;
            }
            const FIntVector floorCell(x, y, getCellZ(column.CaveFloor));
            const FIntVector caveTopCell(x, y, FMath::Min(getCellZ(column.CaveTop), maxCell.Z));
            terrain->EnqueueFillBox(floorCell, caveTopCell, UFudoTerrain::EmptyMaterialId);
            FudoSampleTerrainColumns::FillUpTo(*terrain, floorCell, floorCell, origin.Z + column.CaveFloor, RockMaterialId);
        }
    }
}

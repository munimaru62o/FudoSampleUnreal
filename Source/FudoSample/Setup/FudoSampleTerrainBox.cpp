// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleTerrainBox.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "FudoSampleLog.h"
#include "Grid/FudoGridLibrary.h"
#include "Setup/FudoSampleTerrainColumns.h"
#include "World/FudoTerrain.h"
#include "World/FudoWorldSubsystem.h"

namespace
{
/** The half size of a new box, in centimeters: 16 m x 16 m x 2 m, or 32 x 32 x 4 cells of 0.5 m. */
const FVector DefaultFillExtent(800.0, 800.0, 100.0);
} // namespace

AFudoSampleTerrainBox::AFudoSampleTerrainBox()
{
    PrimaryActorTick.bCanEverTick = false;

    FillBox = CreateDefaultSubobject<UBoxComponent>(TEXT("FillBox"));
    FillBox->SetBoxExtent(DefaultFillExtent);
    FillBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RootComponent = FillBox;
}

void AFudoSampleTerrainBox::BeginPlay()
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
    if (!FillBox->GetComponentRotation().IsNearlyZero())
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: the box is rotated, but it is filled as if it were not"), *GetName());
    }

    // The cells whose centers are inside the box
    const FBox box = FBox::BuildAABB(FillBox->GetComponentLocation(), FillBox->GetScaledBoxExtent());
    FIntVector min;
    FIntVector max;
    if (!UFudoGridLibrary::BoxToCells(terrain->GetSpace(), box, min, max))
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: the box is thinner than a cell on an axis, so no cell is filled"), *GetName());
        return;
    }
    if (TopDrop.IsZero())
    {
        FudoSampleTerrainColumns::FillUpTo(*terrain, min, max, box.Max.Z, FillMaterialId);
        return;
    }
    // Column by column, each up to the slope at its center
    const FFudoGridSpace space = terrain->GetSpace();
    const FVector size = box.GetSize();
    // The highest point of the slope is at the top of the box, so a rising side starts that much lower
    const double startTop = box.Max.Z - FMath::Max(0.0, -TopDrop.X) - FMath::Max(0.0, -TopDrop.Y);
    for (int32 y = min.Y; y <= max.Y; ++y)
    {
        for (int32 x = min.X; x <= max.X; ++x)
        {
            const FVector center = UFudoGridLibrary::CellToLocation(space, FIntVector(x, y, min.Z));
            const double alongX = FMath::Clamp((center.X - box.Min.X) / size.X, 0.0, 1.0);
            const double alongY = FMath::Clamp((center.Y - box.Min.Y) / size.Y, 0.0, 1.0);
            const double top = FMath::Clamp(startTop - TopDrop.X * alongX - TopDrop.Y * alongY, box.Min.Z, box.Max.Z);
            FudoSampleTerrainColumns::FillUpTo(*terrain, FIntVector(x, y, min.Z), FIntVector(x, y, max.Z), top, FillMaterialId);
        }
    }
}

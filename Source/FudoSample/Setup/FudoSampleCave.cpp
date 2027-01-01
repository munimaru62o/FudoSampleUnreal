// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleCave.h"

#include "Async/ParallelFor.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "FudoSampleLog.h"
#include "Grid/FudoGridLibrary.h"
#include "HAL/PlatformTime.h"
#include "Placement/FudoWaterSourceComponent.h"
#include "Setup/FudoSampleCaveShape.h"
#include "World/FudoTerrain.h"
#include "World/FudoWater.h"
#include "World/FudoWorldSubsystem.h"

namespace
{
constexpr double CentimetersPerMeter = 100.0;

// --- Lights ---
/** In the middle of a room, this part of the way up to its ceiling. */
constexpr double LightHeightShare = 0.5;
/** How far a light reaches, as a part of its distance to the walls. */
constexpr double LightReach = 2.2;
/** The distance to the walls of a tunnel, along which its light reaches further than across it (cm). */
constexpr double TunnelLightDistance = 900.0;
const FLinearColor RoomLightColor(1.0f, 0.75f, 0.5f);
const FLinearColor TunnelLightColor(0.55f, 0.75f, 1.0f);

/** How far under the level where it runs out the water of a bowl is at the start (cm). */
constexpr double StartLevelDepth = 10.0;
/** Water shallower than this is not added (cm). */
constexpr double MinStartDepth = 1.0;
} // namespace

AFudoSampleCave::AFudoSampleCave()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    constexpr double HalfHeight = (FFudoSampleCaveShape::Top - FFudoSampleCaveShape::Bottom) / 2.0;
    RockBox = CreateDefaultSubobject<UBoxComponent>(TEXT("RockBox"));
    RockBox->SetupAttachment(RootComponent);
    RockBox->SetRelativeLocation(FVector(0.0, 0.0, FFudoSampleCaveShape::Bottom + HalfHeight));
    RockBox->SetBoxExtent(FVector(FFudoSampleCaveShape::HalfSizeX, FFudoSampleCaveShape::HalfSizeY, HalfHeight));
    RockBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    Spring = CreateDefaultSubobject<UFudoWaterSourceComponent>(TEXT("Spring"));
    Spring->SetupAttachment(RootComponent);
    Spring->SetBoxExtent(FVector(200.0, 200.0, 100.0));
    constexpr float SpringCubicMetersPerSecond = 8.0f;
    Spring->SetCubicMetersPerSecond(SpringCubicMetersPerSecond);

    // One for each room, then one for each tunnel between them
    constexpr int32 LightCount = FFudoSampleCaveShape::RoomCount * 2 - 1;
    for (int32 i = 0; i < LightCount; ++i)
    {
        UPointLightComponent* light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%d"), i));
        light->SetupAttachment(RootComponent);
        light->SetMobility(EComponentMobility::Movable);
        light->SetIntensityUnits(ELightUnits::Candelas);
        Lights.Add(light);
    }
}

void AFudoSampleCave::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    const FFudoSampleCaveShape shape(Seed);
    const TArray<FFudoSampleCaveRoom>& rooms = shape.GetRooms();
    Spring->SetRelativeLocation(rooms[0].Center);

    const auto placeLight = [this](UPointLightComponent& light, const FVector& location, double wallDistance, const FLinearColor& color) {
        light.SetRelativeLocation(location);
        light.SetIntensity(WallBrightness * static_cast<float>(FMath::Square(wallDistance / CentimetersPerMeter)));
        light.SetAttenuationRadius(static_cast<float>(wallDistance * LightReach));
        light.SetLightColor(color);
    };
    for (int32 i = 0; i < rooms.Num(); ++i)
    {
        const FFudoSampleCaveRoom& room = rooms[i];
        placeLight(*Lights[i], room.Center + FVector::UpVector * (room.Height * LightHeightShare), room.Radius, RoomLightColor);
        if (i + 1 < rooms.Num())
        {
            placeLight(*Lights[rooms.Num() + i], room.NextTunnelMiddle, TunnelLightDistance, TunnelLightColor);
        }
    }
}

void AFudoSampleCave::BeginPlay()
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
    UFudoWater* water = subsystem->GetWater();

    const double startSeconds = FPlatformTime::Seconds();
    const FVector origin = GetActorLocation();
    const FFudoGridSpace space = terrain->GetSpace();
    const FVector min(-FFudoSampleCaveShape::HalfSizeX, -FFudoSampleCaveShape::HalfSizeY, FFudoSampleCaveShape::Bottom);
    const FVector max(FFudoSampleCaveShape::HalfSizeX, FFudoSampleCaveShape::HalfSizeY, FFudoSampleCaveShape::Top);
    FIntVector minCell;
    FIntVector maxCell;
    if (!UFudoGridLibrary::BoxToCells(space, FBox(origin + min, origin + max), minCell, maxCell))
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: the terrain cells are too large for the cave"), *GetName());
        return;
    }

    // The columns along X are calculated at once on several threads, and their edits are queued here one after the other
    const FFudoSampleCaveShape shape(Seed);
    const FIntVector cellCount = maxCell - minCell + FIntVector(1, 1, 1);
    TArray<float> rowFills;
    rowFills.SetNumUninitialized(cellCount.X * cellCount.Z);
    for (int32 y = minCell.Y; y <= maxCell.Y; ++y)
    {
        const auto getCell = [&](int32 column) { return FIntVector(minCell.X + column, y, minCell.Z); };
        const auto getPlace = [&](int32 column) { return FVector2D(UFudoGridLibrary::CellToLocation(space, getCell(column)) - origin); };
        const auto getFills = [&](int32 column) { return MakeArrayView(rowFills).Slice(column * cellCount.Z, cellCount.Z); };
        ParallelFor(cellCount.X, [&](int32 column) { shape.GetFills(getPlace(column), getFills(column)); });
        for (int32 column = 0; column < cellCount.X; ++column)
        {
            FillColumn(*terrain, getCell(column), getFills(column));
            if (water != nullptr)
            {
                FillBowls(shape, *water, getPlace(column), getFills(column));
            }
        }
    }
    UE_LOG(LogFudoSample, Log, TEXT("%s: calculated the cave in %.0f ms"), *GetName(), (FPlatformTime::Seconds() - startSeconds) * 1000.0);
}

void AFudoSampleCave::FillColumn(UFudoTerrain& terrain, const FIntVector& minCell, TConstArrayView<float> fills) const
{
    // One edit for all cells in a row that have the same fill
    for (int32 first = 0; first < fills.Num();)
    {
        int32 last = first;
        while (last + 1 < fills.Num() && fills[last + 1] == fills[first])
        {
            ++last;
        }
        if (fills[first] > 0.0f)
        {
            const FIntVector up(0, 0, 1);
            terrain.EnqueueFillBox(minCell + up * first, minCell + up * last, RockMaterialId, fills[first]);
        }
        first = last + 1;
    }
}

void AFudoSampleCave::FillBowls(const FFudoSampleCaveShape& shape, UFudoWater& water, const FVector2D& place, TConstArrayView<float> fills) const
{
    const double cellSize = (FFudoSampleCaveShape::Top - FFudoSampleCaveShape::Bottom) / fills.Num();
    const TArray<FFudoSampleCaveRoom>& rooms = shape.GetRooms();
    for (int32 i = 0; i + 1 < rooms.Num(); ++i)
    {
        const FFudoSampleCaveRoom& room = rooms[i];
        if (FVector2D::Distance(place, FVector2D(room.Center)) > room.Radius)
        {
            continue;
        }

        // --- Floor under the water ---
        const double level = room.OutletLevel - StartLevelDepth;
        int32 floorZ = FMath::FloorToInt32((level - FFudoSampleCaveShape::Bottom) / cellSize);
        while (floorZ > 0 && fills[floorZ] <= 0.0f)
        {
            --floorZ;
        }
        const double floorHeight = FFudoSampleCaveShape::Bottom + (floorZ + fills[floorZ]) * cellSize;

        if (const double depth = level - floorHeight; depth >= MinStartDepth)
        {
            const double cubicMeters = depth * cellSize * cellSize / FMath::Cube(CentimetersPerMeter);
            water.EnqueueAdd(GetActorLocation() + FVector(place, level), static_cast<float>(cubicMeters));
        }
    }
}

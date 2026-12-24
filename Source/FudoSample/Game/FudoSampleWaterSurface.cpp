// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleWaterSurface.h"

#include "Components/BoxComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FudoSampleLog.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Rendering/FudoLowerWaterSurfaceComponent.h"
#include "Rendering/FudoWaterParametersComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/FudoWater.h"
#include "World/FudoWorldSubsystem.h"

namespace
{
/**
 * How far above and below the place of the mesh the water level can be drawn (cm): 1 km.
 * Far more than the levels of the sample. A larger box only makes it harder for the engine to skip drawing the surface.
 */
constexpr double MaxLevelDistance = 100000.0;

/** The most vertices along one side of the mesh. A larger area gets one vertex for every few columns. */
constexpr int32 MaxVerticesPerSide = 1024;

TAutoConsoleVariable<bool> CVarShowWaterSurface{
    TEXT("FudoSample.ShowWaterSurface"),
    true,
    TEXT("Shows the surface that the sample draws the water with (1 to show, 0 to hide, e.g. to see only the debug view of the water)."),
    ECVF_Default,
};
} // namespace

AFudoSampleWaterSurface::AFudoSampleWaterSurface()
{
    // Ticks only to follow FudoSample.ShowWaterSurface
    PrimaryActorTick.bCanEverTick = true;

    DrawBounds = CreateDefaultSubobject<UBoxComponent>(TEXT("DrawBounds"));
    DrawBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DrawBounds->SetMobility(EComponentMobility::Movable);
    RootComponent = DrawBounds;

    Surface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Surface"));
    Surface->SetupAttachment(DrawBounds);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCastShadow(false);
    Surface->bUseAttachParentBound = true;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> material(TEXT("/Game/Materials/M_FudoSampleWater.M_FudoSampleWater"));
    Surface->SetMaterial(0, material.Object);

    WaterParameters = CreateDefaultSubobject<UFudoWaterParametersComponent>(TEXT("WaterParameters"));
    LowerSurface = CreateDefaultSubobject<UFudoLowerWaterSurfaceComponent>(TEXT("LowerSurface"));
}

void AFudoSampleWaterSurface::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    // Here, so it is set when the component begins play
    LowerSurface->Material = Surface->GetMaterial(0);
}

void AFudoSampleWaterSurface::BeginPlay()
{
    Super::BeginPlay();

    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    UFudoWater* water = subsystem != nullptr ? subsystem->GetWater() : nullptr;
    UTexture2D* texture = water != nullptr ? water->GetSurfaceTexture() : nullptr;
    if (texture == nullptr)
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: there is no water to draw"), *GetName());
        return;
    }

    // --- Place ---
    // The actor moves to the middle of the area, so the vertices are relative to it and nothing is rotated or scaled
    const FBox2D bounds = water->GetSurfaceBounds();
    SetActorTransform(FTransform(FVector(bounds.GetCenter(), 0.0)));
    DrawBounds->SetBoxExtent(FVector(bounds.GetExtent(), MaxLevelDistance));

    // --- Vertices ---
    // One for each column (or every few columns), at its center, where the texture has the values of the column itself
    const FIntPoint columnCounts(texture->GetSizeX(), texture->GetSizeY());
    // Each axis has its own stride, so a long and narrow area keeps its vertices across the narrow side
    const FIntPoint strides(FMath::DivideAndRoundUp(columnCounts.X, MaxVerticesPerSide), FMath::DivideAndRoundUp(columnCounts.Y, MaxVerticesPerSide));
    const FIntPoint vertexCounts(FMath::DivideAndRoundUp(columnCounts.X, strides.X), FMath::DivideAndRoundUp(columnCounts.Y, strides.Y));
    const FVector2D columnSize = bounds.GetSize() / FVector2D(columnCounts);
    TArray<FVector> vertices;
    TArray<FVector> normals;
    for (int32 y = 0; y < vertexCounts.Y; ++y)
    {
        for (int32 x = 0; x < vertexCounts.X; ++x)
        {
            const FVector2D column(x * strides.X + 0.5, y * strides.Y + 0.5);
            vertices.Emplace(bounds.Min + column * columnSize - bounds.GetCenter(), 0.0);
            normals.Add(FVector::UpVector);
        }
    }

    // --- Triangles ---
    // Two for each square between four vertices, facing up
    TArray<int32> triangles;
    for (int32 y = 0; y + 1 < vertexCounts.Y; ++y)
    {
        for (int32 x = 0; x + 1 < vertexCounts.X; ++x)
        {
            const int32 corner = y * vertexCounts.X + x;
            const int32 nextX = corner + 1;
            const int32 nextY = corner + vertexCounts.X;
            triangles.Append({ corner, nextY, nextX, nextX, nextY, nextY + 1 });
        }
    }
    // No UVs: the material finds where it is in the water from the world position
    constexpr bool CreatesCollision = false;
    Surface->CreateMeshSection_LinearColor(0, vertices, triangles, normals, {}, {}, {}, CreatesCollision);

    // --- Material ---
    // The mesh has its material slot only now, after the components began play
    if (WaterParameters->UpdateMaterials() == 0)
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: the material of the surface does not read the water (FudoWaterSurface)"), *GetName());
    }
}

void AFudoSampleWaterSurface::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (const bool shouldHide = !CVarShowWaterSurface.GetValueOnGameThread(); IsHidden() != shouldHide)
    {
        SetActorHiddenInGame(shouldHide);
    }
}

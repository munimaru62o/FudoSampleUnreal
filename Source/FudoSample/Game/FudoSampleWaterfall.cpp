// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleWaterfall.h"

#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/FudoWater.h"
#include "World/FudoWorldSubsystem.h"

namespace
{
/** How many vertices a sheet has along the edge, and from before the edge down to the water below. */
constexpr int32 VertexCountAcross = 11;
constexpr int32 VertexCountDown = 14;

/** How far before and after the edge the water is read (cm): about the middle of the column of water there. */
constexpr double ReadDistance = 25.0;

/** The speeds the water can leave the edge with (cm/s). The flow of thin water at an edge is much faster than real water. */
constexpr double MinLeaveSpeed = 80.0;
constexpr double MaxLeaveSpeed = 220.0;

/** From this depth at the edge, the sheet has its full opacity (cm). */
constexpr double FullDepth = 8.0;

/** The sheet is not drawn if the water falls less than this (cm), and has its full opacity from twice this. */
constexpr double MinDrop = 40.0;
} // namespace

AFudoSampleWaterfall::AFudoSampleWaterfall()
{
    PrimaryActorTick.bCanEverTick = true;

    Sheet = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sheet"));
    Sheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sheet->SetCastShadow(false);
    // Over the surface of the water, which is translucent too and would otherwise often be drawn over the lower part of the sheet
    Sheet->SetTranslucentSortPriority(1);
    RootComponent = Sheet;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> material(TEXT("/Game/Materials/M_FudoSampleWaterfall.M_FudoSampleWaterfall"));
    Sheet->SetMaterial(0, material.Object);
}

void AFudoSampleWaterfall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    const UFudoWater* water = subsystem != nullptr ? subsystem->GetWater() : nullptr;
    if (water == nullptr)
    {
        return;
    }
    MakeVertices(*water);

    if (Sheet->GetNumSections() > 0)
    {
        Sheet->UpdateMeshSection_LinearColor(0, Vertices, Normals, UVs, Colors, {});
        return;
    }
    // The triangles never change, so they are made only once
    TArray<int32> triangles;
    for (int32 across = 0; across + 1 < VertexCountAcross; ++across)
    {
        for (int32 down = 0; down + 1 < VertexCountDown; ++down)
        {
            const int32 corner = across * VertexCountDown + down;
            const int32 nextAcross = corner + VertexCountDown;
            triangles.Append({ corner, nextAcross, corner + 1, corner + 1, nextAcross, nextAcross + 1 });
        }
    }
    constexpr bool CreatesCollision = false;
    Sheet->CreateMeshSection_LinearColor(0, Vertices, triangles, Normals, UVs, Colors, {}, CreatesCollision);
}

void AFudoSampleWaterfall::MakeVertices(const UFudoWater& water)
{
    Vertices.Reset();
    Normals.Reset();
    UVs.Reset();
    Colors.Reset();

    const FTransform transform = GetActorTransform();
    const double gravity = FMath::Max(-GetWorld()->GetGravityZ(), 1.0);
    for (int32 acrossIndex = 0; acrossIndex < VertexCountAcross; ++acrossIndex)
    {
        const double acrossShare = static_cast<double>(acrossIndex) / (VertexCountAcross - 1);
        const double across = (acrossShare - 0.5) * Width;

        // --- Water above and below the edge ---
        FFudoWaterSurface above;
        FFudoWaterSurface below;
        const bool isWet = water.FindSurface(transform.TransformPosition(FVector(-ReadDistance, across, 0.0)), above)
            && water.FindSurface(transform.TransformPosition(FVector(ReadDistance * 2.0, across, 0.0)), below);
        const double top = isWet ? above.Level - transform.GetLocation().Z : 0.0;
        const double drop = isWet ? FMath::Max(above.Level - below.Level, 0.0) : 0.0;
        const double speed = FMath::Clamp(FVector::DotProduct(above.Velocity, transform.GetUnitAxis(EAxis::X)), MinLeaveSpeed, MaxLeaveSpeed);

        // --- Opacity ---
        // Fades out at the sides, where the sheet would end in a straight line
        const double depthShare = FMath::Clamp(above.Depth / FullDepth, 0.0, 1.0);
        const double dropShare = FMath::Clamp(drop / MinDrop - 1.0, 0.0, 1.0);
        const double sideShare = FMath::Clamp(FMath::Min(acrossShare, 1.0 - acrossShare) * (VertexCountAcross - 1), 0.0, 1.0);
        const FLinearColor color(1.0f, 1.0f, 1.0f, static_cast<float>(depthShare * dropShare * sideShare));

        // --- Edge ---
        // Starts a little before the edge, where the surface of the water above still covers the ground.
        // Right at the edge that surface already dips into the ground, on its way to the column of water below
        Vertices.Emplace(-ReadDistance, across, top);
        Normals.Add(FVector::UpVector);
        UVs.Emplace(across / 100.0, -ReadDistance / speed);
        Colors.Add(color);

        // --- Fall ---
        const double fallSeconds = FMath::Sqrt(2.0 * drop / gravity);
        for (int32 fallIndex = 0; fallIndex + 1 < VertexCountDown; ++fallIndex)
        {
            const double seconds = fallSeconds * fallIndex / (VertexCountDown - 2);
            const double fallSpeed = gravity * seconds;
            Vertices.Emplace(speed * seconds, across, top - fallSpeed * seconds / 2.0);
            Normals.Add(FVector(fallSpeed, 0.0, speed).GetSafeNormal());
            UVs.Emplace(across / 100.0, seconds);
            Colors.Add(color);
        }
    }
}

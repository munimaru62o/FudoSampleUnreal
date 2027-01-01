// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleWaterfalls.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "World/FudoWorldSubsystem.h"

namespace
{
// --- Which water is drawn ---
/** Water that falls less than this is not drawn (cm). */
constexpr double MinDrop = 40.0;

/** From this drop on, a waterfall has all its streaks, mist and foam. The lower it is, the less of them, so a small step stays calm (cm). */
constexpr double FullDrop = 400.0;

/** Less water than this over one column of an edge is not drawn, e.g. what runs down a slope. It has all its streaks from FullFlow on (m^3/s). */
constexpr float MinFlow = 0.005f;
constexpr float FullFlow = 0.06f;

/** How fast the strength of a waterfall changes (1/s). */
constexpr float FadeSpeed = 2.0f;

/** From this distance to the camera on there are fewer streaks, and none at the second one (cm). */
constexpr double FullDetailDistance = 3000.0;
constexpr double MaxDistance = 12000.0;

/** No more pieces are added then. */
constexpr int32 MaxPieces = 8000;

// --- Streaks ---
/** How many leave the edge over one column in a second. */
constexpr float StreaksPerSecond = 30.0f;
/** How much of their number, size and opacity the streaks of the lowest waterfalls have. */
constexpr float LowStreakCount = 0.35f;
constexpr float LowStreakSize = 0.6f;
constexpr float LowStreakOpacity = 0.4f;

/** The speeds the water can leave the edge with (cm/s). The flow of thin water at an edge is much faster than real water. */
constexpr double MinLeaveSpeed = 80.0;
constexpr double MaxLeaveSpeed = 220.0;

/**
 * They start up to this far before the edge (cm).
 * The surface of the water above fades out there (HideDrops of M_FudoSampleWater), and the streaks take over from it.
 */
constexpr double StartDistance = 60.0;

constexpr float MinStreakSize = 16.0f;
constexpr float MaxStreakSize = 36.0f;
/** A streak is as long as its way in this time (s), within the limits (cm). */
constexpr double StreakSeconds = 0.24;
constexpr double MinStreakLength = 80.0;
constexpr double MaxStreakLength = 260.0;
/** The water breaks up on its way down: the streaks get wider and fainter with the time (1/s). */
constexpr float StreakGrowth = 0.6f;
constexpr float StreakOpacity = 0.6f;
constexpr float StreakFadeInSeconds = 0.1f;

// --- Mist ---
/** How many of the streaks throw up mist at a high waterfall. None at the lowest ones. */
constexpr float MistChance = 0.4f;
constexpr float MinMistSize = 30.0f;
constexpr float MaxMistSize = 75.0f;
constexpr float MistGrowth = 0.9f;
constexpr float MistOpacity = 0.18f;
constexpr double MistRiseSpeed = 190.0;
constexpr double MistSpreadSpeed = 90.0;
/** How much of its speed the mist loses (1/s). */
constexpr double MistDrag = 1.2;

// --- Foam ---
/** How many of the streaks make foam at a high waterfall, and at the lowest ones. */
constexpr float FoamChance = 0.22f;
constexpr float LowFoamChance = 0.04f;
/** How much of their size and opacity the foam and the mist of the lowest waterfalls have. */
constexpr float LowSplashSize = 0.5f;
constexpr float LowSplashOpacity = 0.4f;
constexpr float MinFoamSize = 30.0f;
constexpr float MaxFoamSize = 55.0f;
constexpr float FoamGrowth = 0.35f;
constexpr float FoamOpacity = 0.55f;
constexpr double FoamSpreadSpeed = 110.0;
constexpr double FoamDrag = 1.0;
/** How far it lies over the water, so the two do not cover each other (cm). */
constexpr double FoamHeight = 2.0;
/** There is none on water shallower than this (cm). */
constexpr double MinFoamDepth = 3.0;

constexpr int32 VerticesPerQuad = 4;
constexpr int32 IndicesPerQuad = 6;
/** The meshes grow by this many quads at once, since making a section again takes longer than changing its vertices. */
constexpr int32 QuadsPerBlock = 1024;

constexpr int32 SpraySection = 0;
constexpr int32 FoamSection = 1;

/** The direction along the edge of a waterfall. */
FVector GetAcross(const FVector& direction)
{
    return FVector(-direction.Y, direction.X, 0.0);
}

/** How high a waterfall is, from 0 (MinDrop) to 1 (FullDrop or more). */
float GetHeight(const FFudoWaterfall& water)
{
    return static_cast<float>(FMath::SmoothStep(MinDrop, FullDrop, water.Location.Z - water.LowerLevel));
}

/** From 1 to 0 over the last part of the time, and from 0 to 1 over the first. */
float GetFade(float age, float lifetime, float fadeInSeconds)
{
    return FMath::Min(age / fadeInSeconds, 1.0f) * FMath::SmoothStep(0.0f, 1.0f, 1.0f - age / lifetime);
}
} // namespace

void AFudoSampleWaterfalls::FMeshData::Reset()
{
    Vertices.Reset();
    Normals.Reset();
    UVs.Reset();
    Colors.Reset();
}

void AFudoSampleWaterfalls::FMeshData::AddQuad(const FVector& center, const FVector& halfX, const FVector& halfY, const FLinearColor& color)
{
    Vertices.Append({ center - halfX - halfY, center + halfX - halfY, center - halfX + halfY, center + halfX + halfY });
    UVs.Append({ FVector2D(0.0, 0.0), FVector2D(1.0, 0.0), FVector2D(0.0, 1.0), FVector2D(1.0, 1.0) });
    const FVector normal = FVector::CrossProduct(halfX, halfY).GetSafeNormal();
    for (int32 i = 0; i < VerticesPerQuad; ++i)
    {
        Normals.Add(normal);
        Colors.Add(color);
    }
}

AFudoSampleWaterfalls::AFudoSampleWaterfalls()
{
    PrimaryActorTick.bCanEverTick = true;

    Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    // The vertices are in world space, wherever the actor stands
    Mesh->SetUsingAbsoluteLocation(true);
    Mesh->SetUsingAbsoluteRotation(true);
    Mesh->SetUsingAbsoluteScale(true);
    // Over the surface of the water, which is translucent too and would otherwise often be drawn over the lower part of a waterfall
    Mesh->SetTranslucentSortPriority(1);
    RootComponent = Mesh;

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> sprayMaterial(TEXT("/Game/Materials/M_FudoSampleWaterfall.M_FudoSampleWaterfall"));
    SprayMaterial = sprayMaterial.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> foamMaterial(
        TEXT("/Game/Materials/M_FudoSampleWaterfallFoam.M_FudoSampleWaterfallFoam"));
    FoamMaterial = foamMaterial.Object;
}

void AFudoSampleWaterfalls::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    const UFudoWater* water = subsystem != nullptr ? subsystem->GetWater() : nullptr;
    const APlayerController* player = GetWorld()->GetFirstPlayerController();
    if (water == nullptr || player == nullptr)
    {
        return;
    }
    FVector cameraLocation;
    FRotator cameraRotation;
    player->GetPlayerViewPoint(cameraLocation, cameraRotation);

    UpdateFalls(*water, DeltaSeconds);
    MovePieces(*water, DeltaSeconds);
    AddStreaks(cameraLocation, DeltaSeconds);
    MakeMeshes(cameraLocation);
    UpdateSection(SpraySection, Spray, SprayMaterial);
    UpdateSection(FoamSection, Foam, FoamMaterial);
}

void AFudoSampleWaterfalls::UpdateFalls(const UFudoWater& water, float deltaSeconds)
{
    for (TPair<FIntVector, FFall>& entry : Falls)
    {
        entry.Value.IsFalling = false;
    }

    water.FindWaterfalls(MinDrop, Found);
    for (const FFudoWaterfall& found : Found)
    {
        if (found.CubicMetersPerSecond >= MinFlow)
        {
            const FVector& edge = found.Location;
            FFall& fall = Falls.FindOrAdd(FIntVector(FMath::RoundToInt32(edge.X), FMath::RoundToInt32(edge.Y), FMath::RoundToInt32(edge.Z)));
            fall.Water = found;
            fall.IsFalling = true;
        }
    }

    for (auto entry = Falls.CreateIterator(); entry; ++entry)
    {
        FFall& fall = entry.Value();
        const float flowShare = FMath::GetRangePct(MinFlow, FullFlow, fall.Water.CubicMetersPerSecond);
        const float target = fall.IsFalling ? FMath::Clamp(flowShare, 0.0f, 1.0f) : 0.0f;
        fall.Strength = FMath::FInterpConstantTo(fall.Strength, target, deltaSeconds, FadeSpeed);
        if (!fall.IsFalling && fall.Strength <= 0.0f)
        {
            entry.RemoveCurrent();
        }
    }
}

void AFudoSampleWaterfalls::AddStreaks(const FVector& cameraLocation, float deltaSeconds)
{
    for (TPair<FIntVector, FFall>& entry : Falls)
    {
        FFall& fall = entry.Value;
        const FFudoWaterfall& water = fall.Water;
        const double distance = FVector::Distance(cameraLocation, water.Location);
        const double detail = 1.0 - FMath::Clamp(FMath::GetRangePct(FullDetailDistance, MaxDistance, distance), 0.0, 1.0);
        const float height = GetHeight(water);
        const float streaksPerSecond = StreaksPerSecond * FMath::Lerp(LowStreakCount, 1.0f, height);
        fall.DueStreaks += streaksPerSecond * fall.Strength * static_cast<float>(detail) * deltaSeconds;
        for (; fall.DueStreaks >= 1.0f; fall.DueStreaks -= 1.0f)
        {
            if (Pieces.Num() >= MaxPieces)
            {
                continue;
            }
            const double speed = FMath::Clamp(water.Speed, MinLeaveSpeed, MaxLeaveSpeed) * Random.FRandRange(0.8, 1.2);
            const double startDistance = Random.FRandRange(0.0, StartDistance);
            const double side = Random.FRandRange(-0.5, 0.5) * water.Width;
            const FVector across = GetAcross(water.Direction);

            FPiece& streak = Pieces.AddDefaulted_GetRef();
            streak.Kind = EPieceKind::Streak;
            streak.Location = water.Location + FVector::UpVector * (water.Depth * Random.FRand()) + across * side - water.Direction * startDistance;
            streak.Velocity = water.Direction * speed + across * Random.FRandRange(-15.0, 15.0);
            streak.LowerLevel = water.LowerLevel;
            streak.Height = height;
            streak.SecondsToEdge = static_cast<float>(startDistance / speed);
            streak.Size = Random.FRandRange(MinStreakSize, MaxStreakSize) * FMath::Lerp(LowStreakSize, 1.0f, height);
            // Not longer than its way down, or it would stand out over the edge of a small step
            streak.MaxLength = static_cast<float>(FMath::Min(water.Location.Z - water.LowerLevel, MaxStreakLength));
            streak.Opacity = StreakOpacity * FMath::Lerp(LowStreakOpacity, 1.0f, height);
            streak.Seed = Random.FRand();
        }
    }
}

void AFudoSampleWaterfalls::MovePieces(const UFudoWater& water, float deltaSeconds)
{
    const double gravity = -GetWorld()->GetGravityZ();
    // Backward, so the pieces that AddSplash adds are moved from the next frame on, and removing one does not skip another
    for (int32 i = Pieces.Num() - 1; i >= 0; --i)
    {
        // A copy, since AddSplash can move the array
        FPiece piece = Pieces[i];
        piece.Age += deltaSeconds;
        bool isGone = false;
        switch (piece.Kind)
        {
            case EPieceKind::Streak:
            {
                const float fallSeconds = FMath::Clamp(deltaSeconds - piece.SecondsToEdge, 0.0f, deltaSeconds);
                piece.SecondsToEdge = FMath::Max(piece.SecondsToEdge - deltaSeconds, 0.0f);
                piece.Velocity.Z -= gravity * fallSeconds;
                piece.Location += piece.Velocity * deltaSeconds;
                isGone = piece.Location.Z <= piece.LowerLevel;
                if (isGone)
                {
                    AddSplash(piece);
                }
                break;
            }
            case EPieceKind::Mist:
                piece.Velocity *= FMath::Exp(-MistDrag * deltaSeconds);
                piece.Location += piece.Velocity * deltaSeconds;
                isGone = piece.Age >= piece.Lifetime;
                break;
            case EPieceKind::Foam:
            {
                FFudoWaterSurface surface;
                const bool isInArea = water.FindSurface(piece.Location, surface);
                isGone = !isInArea || surface.Depth < MinFoamDepth || piece.Age >= piece.Lifetime;
                piece.Velocity *= FMath::Exp(-FoamDrag * deltaSeconds);
                piece.Location += (piece.Velocity + FVector(surface.Velocity.X, surface.Velocity.Y, 0.0)) * deltaSeconds;
                piece.Location.Z = surface.Level + FoamHeight;
                break;
            }
        }

        if (isGone)
        {
            Pieces.RemoveAtSwap(i, EAllowShrinking::No);
        }
        else
        {
            Pieces[i] = piece;
        }
    }
}

void AFudoSampleWaterfalls::AddSplash(const FPiece& streak)
{
    if (Pieces.Num() >= MaxPieces)
    {
        return;
    }
    const double angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
    const FVector outward(FMath::Cos(angle), FMath::Sin(angle), 0.0);
    const FVector forward = FVector(streak.Velocity.X, streak.Velocity.Y, 0.0) / 2.0;
    const FVector landing(streak.Location.X, streak.Location.Y, streak.LowerLevel);
    const float size = FMath::Lerp(LowSplashSize, 1.0f, streak.Height);
    const float opacity = FMath::Lerp(LowSplashOpacity, 1.0f, streak.Height);

    // --- Mist ---
    if (Random.FRand() < MistChance * streak.Height)
    {
        FPiece& mist = Pieces.AddDefaulted_GetRef();
        mist.Kind = EPieceKind::Mist;
        mist.Location = landing + FVector::UpVector * 20.0;
        mist.Velocity =
            forward + outward * (MistSpreadSpeed * Random.FRand()) + FVector::UpVector * (MistRiseSpeed * size * Random.FRandRange(0.3, 1.0));
        mist.Lifetime = Random.FRandRange(0.8f, 2.0f);
        mist.Size = Random.FRandRange(MinMistSize, MaxMistSize) * size;
        mist.Opacity = MistOpacity * opacity;
        mist.Seed = Random.FRand();
    }

    // --- Foam ---
    if (Random.FRand() < FMath::Lerp(LowFoamChance, FoamChance, streak.Height))
    {
        FPiece& foam = Pieces.AddDefaulted_GetRef();
        foam.Kind = EPieceKind::Foam;
        foam.Location = landing;
        foam.Velocity = forward + outward * (FoamSpreadSpeed * size * Random.FRand());
        foam.Lifetime = Random.FRandRange(1.2f, 3.0f);
        foam.Size = Random.FRandRange(MinFoamSize, MaxFoamSize) * size;
        foam.Opacity = FoamOpacity * opacity;
        foam.Seed = Random.FRand();
    }
}

void AFudoSampleWaterfalls::MakeMeshes(const FVector& cameraLocation)
{
    Spray.Reset();
    Foam.Reset();
    for (const FPiece& piece : Pieces)
    {
        const FVector toCamera = (cameraLocation - piece.Location).GetSafeNormal();
        // Each piece is turned differently, except the streaks
        const double turn = piece.Seed * UE_DOUBLE_TWO_PI;
        switch (piece.Kind)
        {
            case EPieceKind::Streak:
            {
                const FVector along = piece.Velocity.GetSafeNormal();
                const FVector side = FVector::CrossProduct(along, toCamera).GetSafeNormal();
                const double length =
                    FMath::Min(FMath::Max(piece.Velocity.Size() * StreakSeconds, MinStreakLength), static_cast<double>(piece.MaxLength));
                const float growth = 1.0f + StreakGrowth * piece.Age;
                const float opacity = piece.Opacity * FMath::Min(piece.Age / StreakFadeInSeconds, 1.0f) / growth;
                Spray.AddQuad(piece.Location, side * (piece.Size * growth), along * (length / 2.0), FLinearColor(piece.Seed, 0.0f, 0.0f, opacity));
                break;
            }
            case EPieceKind::Mist:
            {
                FVector right;
                FVector up;
                toCamera.FindBestAxisVectors(right, up);
                const double size = piece.Size * (1.0f + MistGrowth * piece.Age);
                const FVector halfX = (right * FMath::Cos(turn) + up * FMath::Sin(turn)) * size;
                const FVector halfY = (up * FMath::Cos(turn) - right * FMath::Sin(turn)) * size;
                constexpr float FadeInSeconds = 0.15f;
                const float opacity = piece.Opacity * GetFade(piece.Age, piece.Lifetime, FadeInSeconds);
                Spray.AddQuad(piece.Location, halfX, halfY, FLinearColor(piece.Seed, 1.0f, 0.0f, opacity));
                break;
            }
            case EPieceKind::Foam:
            {
                const double size = piece.Size * (1.0f + FoamGrowth * piece.Age);
                const FVector halfX = FVector(FMath::Cos(turn), FMath::Sin(turn), 0.0) * size;
                constexpr float FadeInSeconds = 0.1f;
                const float opacity = piece.Opacity * GetFade(piece.Age, piece.Lifetime, FadeInSeconds);
                Foam.AddQuad(piece.Location, halfX, GetAcross(halfX), FLinearColor(piece.Seed, 0.0f, 0.0f, opacity));
                break;
            }
        }
    }
}

void AFudoSampleWaterfalls::UpdateSection(int32 section, FMeshData& data, UMaterialInterface* material)
{
    const bool isEmpty = data.Vertices.IsEmpty();
    Mesh->SetMeshSectionVisible(section, !isEmpty);
    if (isEmpty)
    {
        return;
    }

    // --- Unused quads ---
    // All at one place, so nothing of them is drawn
    const int32 quadCount = data.Vertices.Num() / VerticesPerQuad;
    const int32 usedQuads = FMath::DivideAndRoundUp(quadCount, QuadsPerBlock) * QuadsPerBlock;
    const int32 quadCapacity = FMath::Max(data.Triangles.Num() / IndicesPerQuad, usedQuads);
    const FVector place = data.Vertices[0];
    while (data.Vertices.Num() < quadCapacity * VerticesPerQuad)
    {
        data.AddQuad(place, FVector::ZeroVector, FVector::ZeroVector, FLinearColor::Transparent);
    }

    if (data.Triangles.Num() == quadCapacity * IndicesPerQuad)
    {
        Mesh->UpdateMeshSection_LinearColor(section, data.Vertices, data.Normals, data.UVs, data.Colors, {});
        return;
    }
    for (int32 quad = data.Triangles.Num() / IndicesPerQuad; quad < quadCapacity; ++quad)
    {
        const int32 corner = quad * VerticesPerQuad;
        data.Triangles.Append({ corner, corner + 2, corner + 1, corner + 1, corner + 2, corner + 3 });
    }
    constexpr bool CreatesCollision = false;
    Mesh->CreateMeshSection_LinearColor(section, data.Vertices, data.Triangles, data.Normals, data.UVs, data.Colors, {}, CreatesCollision);
    Mesh->SetMaterial(section, material);
}

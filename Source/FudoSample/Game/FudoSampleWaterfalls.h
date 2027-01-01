// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"

#include "World/FudoWater.h"

#include "FudoSampleWaterfalls.generated.h"

class UProceduralMeshComponent;

/**
 * @class AFudoSampleWaterfalls
 * @brief Draws the water that falls over the edges of the terrain, anywhere in the level: streaks of water, the mist they throw up, and foam.
 *
 * Fudo does not calculate water in the air: what flows over an edge is at once on the ground below.
 * So this asks the water in every frame where that happens (UFudoWater::FindWaterfalls), and lets soft pieces of water fall there.
 * Many pieces over each other look like one curtain of water, whatever shape the edge has.
 * Waterfalls that appear when the terrain is dug are drawn too.
 *
 * Place one in the level. Where it stands does not matter.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleWaterfalls : public AActor
{
    GENERATED_BODY()

  private:
    /**
     * @struct FFall
     * @brief A waterfall as wide as one column, and how strongly it is drawn now.
     */
    struct FFall
    {
        FFudoWaterfall Water;

        /** 0 to 1. Follows the amount of water slowly, so a waterfall that comes and goes does not flicker. */
        float Strength = 0.0f;

        /** Whether the water still falls there. If not, it fades out with the last values of Water. */
        bool IsFalling = false;

        /** The part of the next streak that is due already. */
        float DueStreaks = 0.0f;
    };

    enum class EPieceKind : uint8
    {
        /** Falls from the edge to the water below. Long and narrow along its way. */
        Streak,
        /** Rises from where a streak lands. */
        Mist,
        /** Lies on the water, and drifts away from the waterfall with it. */
        Foam,
    };

    /**
     * @struct FPiece
     * @brief A soft piece of water, drawn as one quad.
     */
    struct FPiece
    {
        EPieceKind Kind = EPieceKind::Streak;
        FVector Location = FVector::ZeroVector;
        /** cm/s. */
        FVector Velocity = FVector::ZeroVector;

        /** The level of the water below the waterfall, where a streak ends. */
        double LowerLevel = 0.0;
        /** How high the waterfall of a streak is, from 0 to 1: its splash depends on it. */
        float Height = 0.0f;
        /** How long a streak still moves over the edge before it falls (s). */
        float SecondsToEdge = 0.0f;

        /** s. */
        float Age = 0.0f;
        /** How long it is there (s). A streak is there until it lands. */
        float Lifetime = 0.0f;

        /** Half its width (cm). */
        float Size = 0.0f;
        /** The length of a streak is at most this (cm). */
        float MaxLength = 0.0f;
        /** 0 to 1. Before it fades in and out. */
        float Opacity = 0.0f;
        /** 0 to 1. Each piece looks different. */
        float Seed = 0.0f;
    };

    /**
     * @struct FMeshData
     * @brief The quads of a section of the mesh, kept so their memory is used again in every frame.
     */
    struct FMeshData
    {
        void Reset();

        /** Adds a quad. halfX and halfY go from its center to its sides. */
        void AddQuad(const FVector& center, const FVector& halfX, const FVector& halfY, const FLinearColor& color);

        TArray<FVector> Vertices;
        TArray<FVector> Normals;
        TArray<FVector2D> UVs;
        /** Red is the seed of the piece, green whether it is mist, and alpha how much of it there is. */
        TArray<FLinearColor> Colors;
        TArray<int32> Triangles;
    };

  public:
    AFudoSampleWaterfalls();

  public:
    virtual void Tick(float DeltaSeconds) override;

  private:
    /** Brings Falls up to date with the water, and fades them in and out. */
    void UpdateFalls(const UFudoWater& water, float deltaSeconds);

    /** Adds the streaks that leave the edges in this frame. Fewer far from the camera. */
    void AddStreaks(const FVector& cameraLocation, float deltaSeconds);

    /** Moves all pieces, removes the old ones, and adds the mist and the foam where streaks land. */
    void MovePieces(const UFudoWater& water, float deltaSeconds);

    /** Adds the mist and the foam of a streak that lands. */
    void AddSplash(const FPiece& streak);

    /** Makes the quads of all pieces again. */
    void MakeMeshes(const FVector& cameraLocation);

    /** Gives a section of the mesh its quads. */
    void UpdateSection(int32 section, FMeshData& data, UMaterialInterface* material);

  private:
    UPROPERTY(VisibleAnywhere, Category = "Fudo")
    TObjectPtr<UProceduralMeshComponent> Mesh;

    /** For the streaks and the mist. See FMeshData::Colors for the vertex color. The UVs go from 0 to 1 over each piece, V along its way. */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    TObjectPtr<UMaterialInterface> SprayMaterial;

    /** For the foam on the water, with the same vertex color and UVs. */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    TObjectPtr<UMaterialInterface> FoamMaterial;

    /** By the middle of their edges, rounded to whole centimeters. */
    TMap<FIntVector, FFall> Falls;

    /** What FindWaterfalls gave, kept so its memory is used again in every frame. */
    TArray<FFudoWaterfall> Found;

    TArray<FPiece> Pieces;

    FRandomStream Random;

    FMeshData Spray;
    FMeshData Foam;
};

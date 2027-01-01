// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Hash/xxhash.h"

#include "fudo/core/space/Coord.h"

#include "FudoSampleTerrainSurface.generated.h"

class UFudoWorldSubsystem;
class UMaterialInterface;
class UProceduralMeshComponent;

/**
 * @class AFudoSampleTerrainSurface
 * @brief Draws the terrain as a smooth surface with collision, and changes it where the terrain is edited, e.g. to dig a cave and walk into it.
 *
 * Place one in a level. Where it is placed does not matter: the meshes are made where the terrain is.
 * The terrain is drawn whole, so hide or remove what it was captured from.
 *
 * This is how a game draws the terrain itself: it reads the chunks that changed after the steps of a frame (UFudoWorldSubsystem::OnStepped),
 * and makes their meshes again (FudoSampleSurfaceNets).
 * Each vertex has the color of its material in the materials table as its vertex color, for SurfaceMaterial to read.
 *
 * @note The collision is made on other threads, so it follows an edit some frames later.
 */
UCLASS()
class FUDOSAMPLE_API AFudoSampleTerrainSurface : public AActor
{
    GENERATED_BODY()

  public:
    AFudoSampleTerrainSurface();

  protected:
    virtual void BeginPlay() override;

  private:
    /** Makes the surface again where the terrain changed since the last call. */
    void Update();

    /**
     * Makes the mesh of a chunk again, if the cells that it depends on changed.
     *
     * @return Whether they changed.
     */
    bool UpdateChunk(const UFudoWorldSubsystem& subsystem, const fudo::core::ChunkCoord& chunk);

    /** A new component for the mesh of a chunk. */
    UProceduralMeshComponent* CreateMesh(const FVector& location);

  private:
    /** The material of the surface. It can read the color of the terrain's material from the vertex color. */
    UPROPERTY(EditAnywhere, Category = "Fudo")
    TObjectPtr<UMaterialInterface> SurfaceMaterial;

    /** The mesh of each chunk that has a surface. */
    UPROPERTY(Transient)
    TMap<FIntVector, TObjectPtr<UProceduralMeshComponent>> Meshes;

    /** The hash of the cells that each chunk was last made from, also for the chunks without a surface. */
    TMap<FIntVector, FXxHash64> CellHashes;

    /** The revision of the terrain at the last Update. */
    uint64 LastSeenRevision = 0;
};

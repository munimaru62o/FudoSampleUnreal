// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleTerrainSurface.h"

#include "Async/ParallelFor.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "FudoConversion.h"
#include "FudoSampleLog.h"
#include "Game/FudoSampleSurfaceNets.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Settings/FudoMaterialRow.h"
#include "UObject/ConstructorHelpers.h"
#include "World/FudoWorldSubsystem.h"

#include "fudo/core/grid/ChangeTracker.h"
#include "fudo/core/grid/UniqueChunkList.h"
#include "fudo/core/space/CellBox.h"
#include "fudo/core/space/GridSpace.h"
#include "fudo/terrain/Terrain.h"
#include "fudo/world/World.h"

namespace
{
/** Adds a chunk and the 26 around it: their surfaces depend on the cells at its sides, edges and corners too. */
void AddChunkAndAround(const fudo::core::ChunkCoord& chunk, fudo::core::UniqueChunkList<>& chunks)
{
    const fudo::core::CellBox offsets{ fudo::core::CellCoord{ -1, -1, -1 }, fudo::core::CellCoord{ 1, 1, 1 } };
    fudo::core::ForEachCellInBox(offsets, [&](const fudo::core::CellCoord& offset) {
        chunks.Add(fudo::core::ChunkCoord{ chunk.X + offset.X, chunk.Y + offset.Y, chunk.Z + offset.Z });
    });
}

FXxHash64 HashCells(const FFudoSampleChunkCells& cells)
{
    FXxHash64Builder hash;
    hash.Update(cells.SolidFills.GetData(), cells.SolidFills.NumBytes());
    hash.Update(cells.Materials.GetData(), cells.Materials.NumBytes());
    return hash.Finalize();
}
} // namespace

AFudoSampleTerrainSurface::AFudoSampleTerrainSurface()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> material(TEXT("/Game/Materials/M_FudoSampleTerrain.M_FudoSampleTerrain"));
    SurfaceMaterial = material.Object;
}

void AFudoSampleTerrainSurface::BeginPlay()
{
    Super::BeginPlay();

    UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    if (subsystem == nullptr || subsystem->GetTerrain() == nullptr)
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: there is no terrain to draw"), *GetName());
        return;
    }
    // The first step makes the whole surface, after it applied the edits of the actors that fill the terrain
    subsystem->OnStepped.AddUObject(this, &AFudoSampleTerrainSurface::Update);
}

void AFudoSampleTerrainSurface::Update()
{
    const UFudoWorldSubsystem& subsystem = *GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    const fudo::terrain::Terrain& terrain = *subsystem.GetFudoWorld()->GetTerrain();

    fudo::core::UniqueChunkList<> chunks;
    const fudo::core::ChangeReadResult result = terrain.ForEachChangedChunk(
        LastSeenRevision, [&chunks](const fudo::terrain::TerrainChunkChange& change) { AddChunkAndAround(change.Coord, chunks); });
    if (result.NeedsFullRebuild)
    {
        for (int32 index = 0; index < terrain.GetChunkCount(); ++index)
        {
            AddChunkAndAround(terrain.GetChunkView(index).GetCoord(), chunks);
        }
    }
    LastSeenRevision = result.Revision;
    if (chunks.GetChunks().empty())
    {
        return;
    }

    const double startSeconds = FPlatformTime::Seconds();
    // --- Surfaces ---
    // On several threads, since there are thousands of chunks when the whole terrain is made. They only read
    struct FChunkUpdate
    {
        FXxHash64 CellHash;
        FFudoSampleSurface Surface;
        bool HasChanged = false;
    };
    const std::span<const fudo::core::ChunkCoord> coords = chunks.GetChunks();
    TArray<FChunkUpdate> updates;
    updates.SetNum(static_cast<int32>(coords.size()));
    const fudo::core::MaterialRegistry& materials = subsystem.GetFudoWorld()->GetMaterials();
    const double cellSize = FudoConversion::FromFudoLength(terrain.GetSpace().CellSize);
    ParallelFor(updates.Num(), [&](int32 index) {
        FChunkUpdate& update = updates[index];
        const FFudoSampleChunkCells cells = FudoSampleSurfaceNets::ReadCells(terrain, materials, coords[index]);
        update.CellHash = HashCells(cells);
        // Most edits change cells of one chunk only, so most of the chunks around it can be left as they are
        const FXxHash64* lastHash = CellHashes.Find(FudoConversion::FromFudoChunk(coords[index]));
        update.HasChanged = lastHash == nullptr || *lastHash != update.CellHash;
        if (update.HasChanged)
        {
            update.Surface = FudoSampleSurfaceNets::MakeSurface(cells, cellSize);
        }
    });

    // --- Meshes ---
    int32 updatedCount = 0;
    for (int32 index = 0; index < updates.Num(); ++index)
    {
        if (const FChunkUpdate& update = updates[index]; update.HasChanged)
        {
            const FIntVector chunk = FudoConversion::FromFudoChunk(coords[index]);
            CellHashes.Add(chunk, update.CellHash);
            UpdateMesh(subsystem, chunk, update.Surface);
            ++updatedCount;
        }
    }
    UE_LOG(LogFudoSample,
        Log,
        TEXT("%s: made the surface of %d chunks again in %.2f ms"),
        *GetName(),
        updatedCount,
        (FPlatformTime::Seconds() - startSeconds) * 1000.0);
}

void AFudoSampleTerrainSurface::UpdateMesh(const UFudoWorldSubsystem& subsystem, const FIntVector& chunk, const FFudoSampleSurface& surface)
{
    if (surface.Triangles.IsEmpty())
    {
        if (TObjectPtr<UProceduralMeshComponent> mesh; Meshes.RemoveAndCopyValue(chunk, mesh))
        {
            mesh->DestroyComponent();
        }
        return;
    }

    // --- Colors ---
    TMap<fudo::core::MaterialId, FLinearColor> colorsByMaterial;
    TArray<FLinearColor> colors;
    colors.Reserve(surface.Materials.Num());
    for (const fudo::core::MaterialId material : surface.Materials)
    {
        const FLinearColor* color = colorsByMaterial.Find(material);
        if (color == nullptr)
        {
            const FFudoMaterialRow* row = subsystem.FindMaterialRow(material);
            color = &colorsByMaterial.Add(material, row != nullptr ? row->Color : FLinearColor::White);
        }
        colors.Add(*color);
    }

    // --- Mesh ---
    TObjectPtr<UProceduralMeshComponent>& mesh = Meshes.FindOrAdd(chunk);
    if (mesh == nullptr)
    {
        const fudo::core::GridSpace space = subsystem.GetFudoWorld()->GetTerrain()->GetSpace();
        const double chunkSize = fudo::core::GetChunkSizeInCells(space) * FudoConversion::FromFudoLength(space.CellSize);
        mesh = CreateMesh(FVector(chunk) * chunkSize);
    }
    // No UVs, since the material can find its textures from the world position
    constexpr bool CreatesCollision = true;
    mesh->CreateMeshSection_LinearColor(0, surface.Vertices, surface.Triangles, surface.Normals, {}, colors, {}, CreatesCollision);
}

UProceduralMeshComponent* AFudoSampleTerrainSurface::CreateMesh(const FVector& location)
{
    UProceduralMeshComponent* mesh = NewObject<UProceduralMeshComponent>(this);
    mesh->bUseAsyncCooking = true;
    mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    mesh->SetMaterial(0, SurfaceMaterial);
    // At the place of the chunk in the world, wherever the actor is
    mesh->SetUsingAbsoluteLocation(true);
    mesh->SetUsingAbsoluteRotation(true);
    mesh->SetUsingAbsoluteScale(true);
    mesh->SetRelativeLocation(location);
    mesh->SetupAttachment(RootComponent);
    mesh->RegisterComponent();
    return mesh;
}

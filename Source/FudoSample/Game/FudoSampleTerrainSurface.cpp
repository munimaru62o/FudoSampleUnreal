// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleTerrainSurface.h"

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
    int32 updatedCount = 0;
    for (const fudo::core::ChunkCoord& chunk : chunks.GetChunks())
    {
        updatedCount += UpdateChunk(subsystem, chunk) ? 1 : 0;
    }
    UE_LOG(LogFudoSample,
        Log,
        TEXT("%s: made the surface of %d chunks again in %.2f ms"),
        *GetName(),
        updatedCount,
        (FPlatformTime::Seconds() - startSeconds) * 1000.0);
}

bool AFudoSampleTerrainSurface::UpdateChunk(const UFudoWorldSubsystem& subsystem, const fudo::core::ChunkCoord& chunk)
{
    const fudo::world::World& world = *subsystem.GetFudoWorld();
    const fudo::terrain::Terrain& terrain = *world.GetTerrain();
    const FIntVector key = FudoConversion::FromFudoChunk(chunk);

    // Most edits change cells of one chunk only, so most of the chunks around it can be left as they are
    const FFudoSampleChunkCells cells = FudoSampleSurfaceNets::ReadCells(terrain, world.GetMaterials(), chunk);
    const FXxHash64 hash = HashCells(cells);
    if (const FXxHash64* lastHash = CellHashes.Find(key); lastHash != nullptr && *lastHash == hash)
    {
        return false;
    }
    CellHashes.Add(key, hash);

    const double cellSize = FudoConversion::FromFudoLength(terrain.GetSpace().CellSize);
    const FFudoSampleSurface surface = FudoSampleSurfaceNets::MakeSurface(cells, cellSize);
    if (surface.Triangles.IsEmpty())
    {
        if (TObjectPtr<UProceduralMeshComponent> mesh; Meshes.RemoveAndCopyValue(key, mesh))
        {
            mesh->DestroyComponent();
        }
        return true;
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
    TObjectPtr<UProceduralMeshComponent>& mesh = Meshes.FindOrAdd(key);
    if (mesh == nullptr)
    {
        const int32 chunkSize = fudo::core::GetChunkSizeInCells(terrain.GetSpace());
        mesh = CreateMesh(FVector(key) * (chunkSize * cellSize));
    }
    // No UVs, since the material can find its textures from the world position
    constexpr bool CreatesCollision = true;
    mesh->CreateMeshSection_LinearColor(0, surface.Vertices, surface.Triangles, surface.Normals, {}, colors, {}, CreatesCollision);
    return true;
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

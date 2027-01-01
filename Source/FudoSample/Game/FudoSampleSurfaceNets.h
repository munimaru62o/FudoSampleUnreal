// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"

#include "fudo/core/material/Material.h"
#include "fudo/core/space/Coord.h"
#include "fudo/terrain/Terrain.h"

/**
 * @struct FFudoSampleChunkCells
 * @brief The cells that the surface of one chunk depends on: its own, and one more around them on every side.
 */
struct FFudoSampleChunkCells
{
    /** The cells along one axis: those of a chunk and two more. */
    int32 Size = 0;

    // One for each cell, along X first, then Y, then Z. In two arrays, so they have no padding and can be hashed

    /** How much of the cell solid materials fill (fudo::terrain::TerrainCell::Fill). 0 for the other materials. */
    TArray<uint8> SolidFills;

    TArray<fudo::core::MaterialId> Materials;
};

/**
 * @struct FFudoSampleSurface
 * @brief A mesh of the surface of the terrain in one chunk. Positions are relative to the corner of the chunk toward - (cm).
 */
struct FFudoSampleSurface
{
    TArray<FVector> Vertices;
    TArray<FVector> Normals;

    /** The material under each vertex. */
    TArray<fudo::core::MaterialId> Materials;

    /** Three vertices for each triangle, facing out of the ground. */
    TArray<int32> Triangles;
};

/**
 * Makes smooth meshes from the cells of the terrain with Surface Nets.
 *
 * The surface is where the cells go from more than half filled to less, in between the centers of the cells.
 * Every 2 x 2 x 2 cells that it passes through get one vertex, in the middle of where it crosses the edges between their centers,
 * and every two neighboring cells on its two sides get a quad between the four vertices around them.
 *
 * - Chunks fit together without gaps: a vertex depends only on its 8 cells, so the chunks that share it put it at the same place.
 * - It differs from the ground that the water and the wind see (the tops of the fills) by up to about half a cell, mostly at edges and corners.
 * - A layer of cells at most half filled over nothing is too thin to be drawn.
 */
namespace FudoSampleSurfaceNets
{
/** Reads the cells for the surface of a chunk, which does not have to exist (the surface of the chunk next to it can reach into it). */
FFudoSampleChunkCells ReadCells(
    const fudo::terrain::Terrain& terrain, const fudo::core::MaterialRegistry& materials, const fudo::core::ChunkCoord& chunk);

/**
 * The surface of a chunk. Empty if the surface does not pass through it.
 *
 * @param cellSize The edge of a cell (cm).
 */
FFudoSampleSurface MakeSurface(const FFudoSampleChunkCells& cells, double cellSize);
} // namespace FudoSampleSurfaceNets

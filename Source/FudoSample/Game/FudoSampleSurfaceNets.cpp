// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleSurfaceNets.h"

#include <optional>

#include "fudo/core/grid/ChunkView.h"
#include "fudo/core/space/BoxChunks.h"
#include "fudo/core/space/CellBox.h"
#include "fudo/core/space/GridSpace.h"
#include "fudo/terrain/TerrainCell.h"

namespace
{
/** A cell is inside the ground if it is filled more than this. */
constexpr double SurfaceFillRatio = 0.5;

constexpr int32 AxisCount = 3;
constexpr int32 CornerCount = 8;

/** The cells of a 2 x 2 x 2 block, relative to its first one: bit 0 of the corner is X, bit 1 is Y and bit 2 is Z. */
FIntVector GetCornerOffset(int32 corner)
{
    return FIntVector(corner & 1, (corner >> 1) & 1, (corner >> 2) & 1);
}

int32 ToIndex(int32 size, const FIntVector& cell)
{
    return (cell.Z * size + cell.Y) * size + cell.X;
}

bool IsInside(double fillRatio)
{
    return fillRatio > SurfaceFillRatio;
}

double GetFillRatio(const FFudoSampleChunkCells& cells, const FIntVector& cell)
{
    return fudo::terrain::GetFillRatio(cells.SolidFills[ToIndex(cells.Size, cell)]);
}

/** How fast the fill changes along each axis at a place in a block (0 to 1 along each axis), blended from its 8 cells. */
FVector GetFillGradient(const double (&fillRatios)[CornerCount], const FVector& place)
{
    FVector gradient = FVector::ZeroVector;
    for (int32 corner = 0; corner < CornerCount; ++corner)
    {
        const FIntVector offset = GetCornerOffset(corner);
        for (int32 axis = 0; axis < AxisCount; ++axis)
        {
            double weight = offset[axis] == 1 ? 1.0 : -1.0;
            for (int32 otherAxis = 0; otherAxis < AxisCount; ++otherAxis)
            {
                if (otherAxis != axis)
                {
                    weight *= offset[otherAxis] == 1 ? place[otherAxis] : 1.0 - place[otherAxis];
                }
            }
            gradient[axis] += weight * fillRatios[corner];
        }
    }
    return gradient;
}

/**
 * Adds the vertex of a block of 2 x 2 x 2 cells if the surface passes through it.
 *
 * @param block The first cell of the block, in the coordinates of cells.
 * @return The index of the vertex, or INDEX_NONE if there is none.
 */
int32 AddVertex(const FFudoSampleChunkCells& cells, const FIntVector& block, double cellSize, FFudoSampleSurface& surface)
{
    double fillRatios[CornerCount];
    int32 fullestCorner = 0;
    for (int32 corner = 0; corner < CornerCount; ++corner)
    {
        fillRatios[corner] = GetFillRatio(cells, block + GetCornerOffset(corner));
        // The higher one of two, so the top layer of the ground gives its material to the surface over it
        fullestCorner = fillRatios[corner] >= fillRatios[fullestCorner] ? corner : fullestCorner;
    }

    // --- Place ---
    FVector crossingSum = FVector::ZeroVector;
    int32 crossingCount = 0;
    for (int32 corner = 0; corner < CornerCount; ++corner)
    {
        for (int32 axis = 0; axis < AxisCount; ++axis)
        {
            const int32 nextCorner = corner | (1 << axis);
            if (nextCorner == corner || IsInside(fillRatios[corner]) == IsInside(fillRatios[nextCorner]))
            {
                continue;
            }
            FVector crossing(GetCornerOffset(corner));
            crossing[axis] = (SurfaceFillRatio - fillRatios[corner]) / (fillRatios[nextCorner] - fillRatios[corner]);
            crossingSum += crossing;
            ++crossingCount;
        }
    }
    if (crossingCount == 0)
    {
        return INDEX_NONE;
    }
    const FVector place = crossingSum / crossingCount;

    // --- Vertex ---
    // From the cells' centers to the corner of the chunk, which is one cell after the first one in cells
    constexpr double CenterFromChunk = 0.5 - 1.0;
    surface.Vertices.Add((FVector(block) + place + FVector(CenterFromChunk)) * cellSize);
    surface.Normals.Add((-GetFillGradient(fillRatios, place)).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector));
    surface.Materials.Add(cells.Materials[ToIndex(cells.Size, block + GetCornerOffset(fullestCorner))]);
    return surface.Vertices.Num() - 1;
}

/**
 * Adds the two triangles of a quad.
 *
 * @param quad Its vertices in order around it, clockwise when seen from outside the ground.
 */
void AddQuad(const int32 (&quad)[4], FFudoSampleSurface& surface)
{
    // Split along the shorter diagonal, which follows the shape better
    const double diagonal = FVector::DistSquared(surface.Vertices[quad[0]], surface.Vertices[quad[2]]);
    const double otherDiagonal = FVector::DistSquared(surface.Vertices[quad[1]], surface.Vertices[quad[3]]);
    if (diagonal <= otherDiagonal)
    {
        surface.Triangles.Append({ quad[0], quad[1], quad[2], quad[0], quad[2], quad[3] });
    }
    else
    {
        surface.Triangles.Append({ quad[1], quad[2], quad[3], quad[1], quad[3], quad[0] });
    }
}
} // namespace

namespace FudoSampleSurfaceNets
{
FFudoSampleChunkCells ReadCells(
    const fudo::terrain::Terrain& terrain, const fudo::core::MaterialRegistry& materials, const fudo::core::ChunkCoord& chunk)
{
    const fudo::core::GridSpace& space = terrain.GetSpace();
    const int32 chunkSize = fudo::core::GetChunkSizeInCells(space);
    FFudoSampleChunkCells cells;
    cells.Size = chunkSize + 2;
    const int32 cellCount = cells.Size * cells.Size * cells.Size;
    cells.SolidFills.SetNumZeroed(cellCount);
    cells.Materials.SetNumZeroed(cellCount);

    const fudo::core::CellCoord firstCell = fudo::core::ChunkToCell(space, chunk) + fudo::core::CellCoord{ -1, -1, -1 };
    const int32 last = cells.Size - 1;
    const fudo::core::CellBox box{ firstCell, firstCell + fudo::core::CellCoord{ last, last, last } };
    fudo::core::ForEachChunkInBox(space, box, [&](const fudo::core::ChunkCoord& partChunk, const fudo::core::CellBox& local) {
        const std::optional<fudo::core::ChunkView<fudo::terrain::TerrainCell>> view = terrain.FindChunkView(partChunk);
        // The cells of a chunk that does not exist are empty
        if (!view.has_value())
        {
            return;
        }
        const fudo::core::CellCoord offset = fudo::core::ChunkToCell(space, partChunk) - firstCell;
        fudo::core::ForEachCellInBox(local, [&](const fudo::core::CellCoord& localCell) {
            const fudo::terrain::TerrainCell& terrainCell = view->Get(localCell);
            if (!materials.Get(terrainCell.Material).IsSolid)
            {
                return;
            }
            const fudo::core::CellCoord cell = localCell + offset;
            const int32 index = ToIndex(cells.Size, FIntVector(cell.X, cell.Y, cell.Z));
            cells.SolidFills[index] = terrainCell.Fill;
            cells.Materials[index] = terrainCell.Material;
        });
    });
    return cells;
}

FFudoSampleSurface MakeSurface(const FFudoSampleChunkCells& cells, double cellSize)
{
    FFudoSampleSurface surface;

    // --- Vertices ---
    // One less than the cells along each axis, since a block has two
    const int32 blockSize = cells.Size - 1;
    TArray<int32> blockVertices;
    blockVertices.Reserve(blockSize * blockSize * blockSize);
    for (int32 z = 0; z < blockSize; ++z)
    {
        for (int32 y = 0; y < blockSize; ++y)
        {
            for (int32 x = 0; x < blockSize; ++x)
            {
                blockVertices.Add(AddVertex(cells, FIntVector(x, y, z), cellSize, surface));
            }
        }
    }
    if (surface.Vertices.IsEmpty())
    {
        return surface;
    }

    // --- Quads ---
    // Between each cell of the chunk itself and the next one along each axis, so every quad belongs to one chunk
    for (int32 z = 1; z < blockSize; ++z)
    {
        for (int32 y = 1; y < blockSize; ++y)
        {
            for (int32 x = 1; x < blockSize; ++x)
            {
                const FIntVector cell(x, y, z);
                const bool isInside = IsInside(GetFillRatio(cells, cell));
                for (int32 axis = 0; axis < AxisCount; ++axis)
                {
                    FIntVector next = cell;
                    ++next[axis];
                    if (IsInside(GetFillRatio(cells, next)) == isInside)
                    {
                        continue;
                    }
                    // The four blocks that have both cells, around the line between them
                    FIntVector beforeA = FIntVector::ZeroValue;
                    FIntVector beforeB = FIntVector::ZeroValue;
                    beforeA[(axis + 1) % AxisCount] = 1;
                    beforeB[(axis + 2) % AxisCount] = 1;
                    const int32 first = blockVertices[ToIndex(blockSize, cell - beforeA - beforeB)];
                    const int32 nextA = blockVertices[ToIndex(blockSize, cell - beforeB)];
                    const int32 opposite = blockVertices[ToIndex(blockSize, cell)];
                    const int32 nextB = blockVertices[ToIndex(blockSize, cell - beforeA)];
                    if (isInside)
                    {
                        AddQuad({ first, nextB, opposite, nextA }, surface);
                    }
                    else
                    {
                        AddQuad({ first, nextA, opposite, nextB }, surface);
                    }
                }
            }
        }
    }
    return surface;
}
} // namespace FudoSampleSurfaceNets

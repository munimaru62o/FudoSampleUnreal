// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleTerrainColumns.h"

#include "Grid/FudoGridLibrary.h"
#include "World/FudoTerrain.h"

namespace FudoSampleTerrainColumns
{
void FillUpTo(UFudoTerrain& terrain, const FIntVector& min, const FIntVector& max, double top, int32 materialId)
{
    const FFudoGridSpace space = terrain.GetSpace();
    const double cellSize = UFudoGridLibrary::GetCellSize(space);
    const auto getBottom = [&](int32 z) { return UFudoGridLibrary::CellToLocation(space, FIntVector(min.X, min.Y, z)).Z - cellSize / 2.0; };
    // The cells up to the top are filled completely, and the one that the top cuts through partly
    int32 partZ = min.Z;
    while (partZ <= max.Z && getBottom(partZ) + cellSize <= top)
    {
        ++partZ;
    }
    if (partZ > min.Z)
    {
        terrain.EnqueueFillBox(min, FIntVector(max.X, max.Y, partZ - 1), materialId);
    }
    if (const double share = partZ <= max.Z ? (top - getBottom(partZ)) / cellSize : 0.0; share > 0.0)
    {
        terrain.EnqueueFillBox(FIntVector(min.X, min.Y, partZ), FIntVector(max.X, max.Y, partZ), materialId, static_cast<float>(share));
    }
}
} // namespace FudoSampleTerrainColumns

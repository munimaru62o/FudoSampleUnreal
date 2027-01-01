// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"

class UFudoTerrain;

namespace FudoSampleTerrainColumns
{
/**
 * Queues the edits that fill the columns of cells from min to max (both included) up to top (cm).
 * The cell that top cuts through is filled partly, and the cells above it are left as they are.
 */
void FillUpTo(UFudoTerrain& terrain, const FIntVector& min, const FIntVector& max, double top, int32 materialId);
} // namespace FudoSampleTerrainColumns

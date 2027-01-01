// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"

/**
 * @struct FFudoSampleCaveColumn
 * @brief The ground and the cave at one place seen from above. Heights are relative to the origin of the shape (cm).
 */
struct FFudoSampleCaveColumn
{
    bool HasCave() const { return CaveTop > CaveFloor; }

    double GroundTop = 0.0;

    double CaveFloor = 0.0;

    /** The same as CaveFloor if there is no cave. Above GroundTop where the cave is open to the sky (its mouth). */
    double CaveTop = 0.0;
};

/**
 * The shape of the ground of L_FudoCave: a hill with a wide cave through it.
 *
 * From -Y to +Y: a river that flows toward +X, the hill, and low ground.
 * - The cave is open toward the low ground, and ends at a wall before the river.
 *   The river is higher than the bed of the stream in the cave, so it runs through the cave once the wall is dug.
 * - The middle of the cave is a hall with a ledge on its side toward +X. Water on the ledge falls into a pool, and runs along the stream.
 * - The cave is 12 m wide or more, to be several cells of the wind across.
 */
namespace FudoSampleCaveShape
{
/** Half the size of the ground along X and Y (cm). */
extern const FVector2D HalfSize;

/** The lowest and the highest place of the ground (cm). */
constexpr double Bottom = -400.0;
constexpr double Top = 2600.0;

/** The ground and the cave at a place relative to the middle (cm). */
FFudoSampleCaveColumn GetColumn(const FVector2D& place);
} // namespace FudoSampleCaveShape

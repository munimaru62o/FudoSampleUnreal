// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#pragma once

#include "CoreMinimal.h"

/**
 * @struct FFudoSampleCaveRoom
 * @brief A room of a cave: a dome over a bowl that holds water, with dry banks beside the way of the water (cm).
 */
struct FFudoSampleCaveRoom
{
    /** In the middle of the room, at the height where the dome and the bowl meet. */
    FVector Center = FVector::ZeroVector;

    /** Seen from above. */
    double Radius = 0.0;

    /** From Center up to the ceiling. */
    double Height = 0.0;

    /** From Center down to the bottom of the bowl. */
    double Depth = 0.0;

    /** The level that the water of the room rises to before it runs out into the next one. Unused in the last room, which has no way out. */
    double OutletLevel = 0.0;

    // The way of the water through the room, seen from above: from WaterStart over Center to WaterEnd
    FVector2D WaterStart = FVector2D::ZeroVector;
    FVector2D WaterEnd = FVector2D::ZeroVector;

    /** How far the water reaches to the sides of its way. */
    double WaterHalfWidth = 0.0;

    /** In the middle of the tunnel that the water runs out through. Unused in the last room. */
    FVector NextTunnelMiddle = FVector::ZeroVector;
};

/**
 * @class FFudoSampleCaveShape
 * @brief The shape of a large cave in a block of rock, made from a seed. Positions are relative to the middle of the block (cm).
 *
 * - The main rooms follow each other from -X to +X, and each is lower than the one before.
 *   A tunnel leads from the edge of each room to a place high in the wall of the next one. So water from the first room
 *   fills one bowl after the other, and falls into each room. The last bowl is a deep lake that takes a long time to fill.
 * - Dry tunnels join rooms that are not next to each other.
 * - The cave is open to the outside at -X, and through a hole in the ceiling of the largest room.
 *   At +X, a tunnel ends at a wall: once it is dug, the wind blows through the cave.
 * - Noise makes the walls rough, and dripstones stand on the floors and hang from the ceilings.
 *
 * Usage:
 * @code
 * const FFudoSampleCaveShape shape(seed);
 * shape.GetFills(place, fills);   // One column of cells, from FFudoSampleCaveShape::Bottom up
 * @endcode
 */
class FFudoSampleCaveShape
{
  private:
    /**
     * @struct FTunnel
     * @brief A part of a tunnel between two points of its floor.
     */
    struct FTunnel
    {
        FVector Start;
        FVector End;
        double Radius;
        /** Whether a narrow channel in the floor keeps the way for the water free, however rough the floor is. */
        bool HasChannel;
    };

    /**
     * @struct FDripstone
     * @brief A cone that stands on a floor or hangs from a ceiling.
     */
    struct FDripstone
    {
        FVector Base;
        double Radius;
        /** Below 0 if it hangs. */
        double Height;
    };

  public:
    /** Half the size of the block along X and Y. */
    static constexpr double HalfSizeX = 11200.0;
    static constexpr double HalfSizeY = 7200.0;

    static constexpr double Bottom = -3200.0;
    static constexpr double Top = 3200.0;

    static constexpr int32 RoomCount = 5;

  public:
    explicit FFudoSampleCaveShape(int32 seed);

  public:
    /** The main rooms, from the first one that the water runs through to the last one. */
    const TArray<FFudoSampleCaveRoom>& GetRooms() const { return Rooms; }

    /**
     * Writes how much of each cell in a column is rock (0 to 1), from Bottom up. Can be called from several threads at once.
     *
     * @param place The center of the column.
     * @param fills One for each cell, so the size of a cell is the height of the block divided by their number.
     */
    void GetFills(const FVector2D& place, TArrayView<float> fills) const;

  private:
    void MakeRooms(FRandomStream& random);

    /** Finds the way of the water through each room, after all of them were made. */
    void FindWaterWays();
    void MakeTunnels(FRandomStream& random);
    void MakeDripstones(FRandomStream& random);

    /** Adds the parts of a winding tunnel between two points of its floor. Returns the middle of the tunnel. */
    FVector AddTunnel(FRandomStream& random, const FVector& start, const FVector& end, double radius, bool hasChannel);

    /** The distance to the rock around a room without its roughness (cm), as in the .cpp. */
    double GetRoomDistance(const FFudoSampleCaveRoom& room, const FVector& position) const;

    /** How rough the walls are at a place: how far they are moved (cm). */
    double GetRoughness(const FVector& position) const;

  private:
    /** Moves the noise, so each seed has its own. */
    FVector NoiseOffset = FVector::ZeroVector;

    TArray<FFudoSampleCaveRoom> Rooms;
    TArray<FTunnel> Tunnels;
    TArray<FDripstone> Dripstones;
};

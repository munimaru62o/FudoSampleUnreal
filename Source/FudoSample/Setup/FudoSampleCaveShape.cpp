// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleCaveShape.h"

// All lengths in this file are in centimeters.
// Distances are to the surface of the rock: above 0 in the rock, and below 0 in the open. They are only exact near simple shapes.
namespace
{
// --- Rooms ---
/** What is the same for every seed about a main room. */
struct FRoomPlan
{
    double X;
    double Z;
    double Radius;
    double Height;
    double Depth;
};

constexpr FRoomPlan RoomPlans[FFudoSampleCaveShape::RoomCount] = {
    { -8400.0, 1500.0, 1500.0, 1000.0, 250.0 },
    { -4600.0, 850.0, 1700.0, 1200.0, 300.0 },
    { -200.0, 50.0, 2600.0, 2000.0, 350.0 },
    { 4100.0, -650.0, 1700.0, 1300.0, 300.0 },
    { 7600.0, -1400.0, 2500.0, 2000.0, 1100.0 },
};

/** How much the outline of a room differs from a circle, as a part of its radius, and how often it goes in and out around it. */
constexpr double OutlineRoughness = 0.45;
constexpr double OutlineFrequency = 1.3;

/** How far the water reaches to the sides of its way, as a part of the radius of the room. The last room is mostly a lake. */
constexpr double WaterHalfWidthShare = 0.34;
constexpr double LakeHalfWidthShare = 0.6;
/** How wide the slope from the bowl up to the banks is, as a part of the radius, and how high the banks are over the water. */
constexpr double BankSlopeShare = 0.28;
constexpr double BankHeight = 260.0;

/** The room with the hole in its ceiling. */
constexpr int32 LargestRoom = 2;

/** The rooms are on both sides of the middle in turn, so the tunnels between them wind. */
constexpr double MinRoomY = 1500.0;
constexpr double MaxRoomY = 3300.0;

// --- Tunnels ---
/** Several cells of the wind (4 m) across, so the wind finds its way through. */
constexpr double MainTunnelRadius = 550.0;
constexpr double DryTunnelRadius = 420.0;
constexpr double HoleRadius = 600.0;
constexpr int32 TunnelPartCount = 7;
/** How far a tunnel bends to the sides, as a part of its length. */
constexpr double TunnelBend = 0.14;
/** The middle of its round cross section is this part of its radius above its floor. */
constexpr double TunnelMiddle = 0.45;
/** Where a tunnel starts and ends, as parts of the radius of the rooms. */
constexpr double TunnelStartShare = 0.7;
constexpr double TunnelEndShare = 0.86;
/** How much the floor of a main tunnel falls from its start to its end. */
constexpr double MainTunnelFall = 120.0;

constexpr double ChannelRadius = 150.0;
/** How far the bottom of the channel is under the floor of the tunnel. */
constexpr double ChannelDepth = 70.0;

/** Under the end of each main tunnel, the rock is cut straight down, so the water falls freely. Parts of the radius of the room. */
constexpr double FallShare = 0.8;
constexpr double FallRadiusShare = 0.14;

/** How high over the water the ways in and out and the dry tunnels are. */
constexpr double EntranceHeight = 250.0;
constexpr double DryTunnelHeight = 350.0;
constexpr double ExitHeight = 500.0;

/**
 * Nothing is open further toward +X, which leaves a wall of 4 m.
 * It is between two cells of the wind, so no cell has both the air outside and the air in the cave.
 */
constexpr double WallX = FFudoSampleCaveShape::HalfSizeX - 400.0;

// --- Roughness ---
constexpr double LargeRoughness = 260.0;
constexpr double LargeRoughnessLength = 1100.0;
constexpr double SmallRoughness = 90.0;
constexpr double SmallRoughnessLength = 330.0;
constexpr double MaxRoughness = LargeRoughness + SmallRoughness;
/** The roughness changes faster along Z, so the walls look like layers of rock. */
constexpr double RoughnessStretchZ = 1.8;

/** The floors of the tunnels are smoother, so the water stays on its way. The full roughness begins this high over them. */
constexpr double FloorRoughnessShare = 0.12;
constexpr double FullRoughnessHeight = 300.0;

// --- Dripstones ---
/** One for each of this area of a room (cm^2). */
constexpr double DripstoneArea = 500.0 * 500.0;
constexpr double MinDripstoneRadius = 60.0;
constexpr double MaxDripstoneRadius = 190.0;
/** The height of a dripstone, as a part of its radius. */
constexpr double MinDripstoneSlope = 2.5;
constexpr double MaxDripstoneSlope = 5.0;
/** How far a dripstone reaches into the rock, getting wider, so that it is joined to a rough floor or ceiling. */
constexpr double DripstoneRoot = 300.0;
/** Pillars from the floor to the ceiling are two dripstones that meet. */
constexpr int32 PillarsPerRoom = 3;
constexpr double MinPillarRadius = 200.0;
constexpr double MaxPillarRadius = 380.0;

// --- Joining the shapes ---
constexpr double RoomBlend = 250.0;
constexpr double DripstoneBlend = 60.0;

// --- Ground over the cave ---
constexpr double GroundHeight = 2850.0;
constexpr double GroundRoughness = 250.0;
constexpr double GroundRoughnessLength = 2500.0;

/** Far in the rock. */
constexpr double FarDistance = 1.0e6;

/** The smaller of two distances, with a round transition as wide as blend. */
double BlendMin(double a, double b, double blend)
{
    const double share = FMath::Max(blend - FMath::Abs(a - b), 0.0) / blend;
    return FMath::Min(a, b) - share * share * blend / 4.0;
}

double BlendMax(double a, double b, double blend)
{
    return -BlendMin(-a, -b, blend);
}

/** The distance to the line between two points. */
double GetLineDistance(const FVector& start, const FVector& end, const FVector& position)
{
    const FVector line = end - start;
    const double share = FMath::Clamp(FVector::DotProduct(position - start, line) / line.SizeSquared(), 0.0, 1.0);
    return (position - (start + line * share)).Size();
}

/** The height of the floor of a tunnel at the nearest place seen from above. */
double GetTunnelFloor(const FVector& start, const FVector& end, const FVector& position)
{
    const FVector2D line(end - start);
    const double lengthSquared = FMath::Max(line.SizeSquared(), 1.0);
    const double share = FMath::Clamp(FVector2D::DotProduct(FVector2D(position - start), line) / lengthSquared, 0.0, 1.0);
    return FMath::Lerp(start.Z, end.Z, share);
}

/** The distance to the line between two points seen from above. */
double GetFlatLineDistance(const FVector2D& start, const FVector2D& end, const FVector2D& place)
{
    // Not exactly the same points, also for a line straight up
    const FVector flatEnd(end.X + 1.0, end.Y, 0.0);
    return GetLineDistance(FVector(start, 0.0), flatEnd, FVector(place, 0.0));
}

/** The distance to the rock around a part of a tunnel. Its floor is flat. */
double GetTunnelDistance(const FVector& start, const FVector& end, double radius, const FVector& position)
{
    const FVector middle = position - FVector::UpVector * (radius * TunnelMiddle);
    const double round = GetLineDistance(start, end, middle) - radius;
    return FMath::Max(round, GetTunnelFloor(start, end, position) - position.Z);
}

} // namespace

FFudoSampleCaveShape::FFudoSampleCaveShape(int32 seed)
{
    FRandomStream random(seed);
    constexpr double MaxNoiseOffset = 50000.0;
    NoiseOffset.X = random.FRandRange(0.0, MaxNoiseOffset);
    NoiseOffset.Y = random.FRandRange(0.0, MaxNoiseOffset);
    NoiseOffset.Z = random.FRandRange(0.0, MaxNoiseOffset);
    MakeRooms(random);
    FindWaterWays();
    MakeTunnels(random);
    MakeDripstones(random);
}

void FFudoSampleCaveShape::MakeRooms(FRandomStream& random)
{
    double side = random.FRand() < 0.5 ? -1.0 : 1.0;
    for (const FRoomPlan& plan : RoomPlans)
    {
        const FVector center(plan.X, side * random.FRandRange(MinRoomY, MaxRoomY), plan.Z);
        Rooms.Add(FFudoSampleCaveRoom{ center, plan.Radius, plan.Height, plan.Depth, plan.Z - ChannelDepth });
        side = -side;
    }
}

void FFudoSampleCaveShape::FindWaterWays()
{
    for (int32 i = 0; i < RoomCount; ++i)
    {
        FFudoSampleCaveRoom& room = Rooms[i];
        const bool isLast = i + 1 == RoomCount;
        // The water comes from the middle of the first room, and stays in the last one
        const FVector2D center(room.Center);
        const FVector2D before(Rooms[FMath::Max(i - 1, 0)].Center);
        const FVector2D next(Rooms[FMath::Min(i + 1, RoomCount - 1)].Center);
        room.WaterStart = center + (before - center).GetSafeNormal() * room.Radius;
        room.WaterEnd = center + (next - center).GetSafeNormal() * room.Radius;
        room.WaterHalfWidth = room.Radius * (isLast ? LakeHalfWidthShare : WaterHalfWidthShare);
    }
}

double FFudoSampleCaveShape::GetRoomDistance(const FFudoSampleCaveRoom& room, const FVector& position) const
{
    // --- Banks ---
    const FVector2D place(position);
    const FVector2D center(room.Center);
    const double fromWay = FMath::Min(GetFlatLineDistance(room.WaterStart, center, place), GetFlatLineDistance(center, room.WaterEnd, place));
    const double bankShare = FMath::SmoothStep(room.WaterHalfWidth, room.WaterHalfWidth + room.Radius * BankSlopeShare, fromWay);
    const double floorHeight = room.Center.Z - room.Depth + bankShare * (room.Depth + BankHeight);

    // --- Outline ---
    // Only round where the water comes in and runs out, so the tunnels always meet the wall at the same place
    const FVector2D direction = (place - center).GetSafeNormal();
    const double outline = FMath::PerlinNoise2D(direction * OutlineFrequency + FVector2D(NoiseOffset + room.Center) / room.Radius);
    const double radius = room.Radius * (1.0 + bankShare * OutlineRoughness * outline);

    // --- Dome and bowl ---
    const FVector fromCenter = position - room.Center;
    const double halfHeight = fromCenter.Z > 0.0 ? room.Height : room.Depth;
    const double share = FVector(fromCenter.X / radius, fromCenter.Y / radius, fromCenter.Z / halfHeight).Size();
    // Along the line from the center, the surface is where share is 1
    const double distance = fromCenter.Size();
    const double domeDistance = share > UE_SMALL_NUMBER ? distance - distance / share : -halfHeight;
    return BlendMax(domeDistance, floorHeight - position.Z, RoomBlend);
}

void FFudoSampleCaveShape::MakeTunnels(FRandomStream& random)
{
    // --- Main tunnels, which the water runs through ---
    for (int32 i = 0; i + 1 < RoomCount; ++i)
    {
        FFudoSampleCaveRoom& room = Rooms[i];
        const FFudoSampleCaveRoom& next = Rooms[i + 1];
        const FVector2D direction = FVector2D(next.Center - room.Center).GetSafeNormal();
        const FVector start = room.Center + FVector(direction * (room.Radius * TunnelStartShare), 0.0);
        FVector end = next.Center - FVector(direction * (next.Radius * TunnelEndShare), 0.0);
        end.Z = start.Z - MainTunnelFall;
        constexpr bool HasChannel = true;
        room.NextTunnelMiddle = AddTunnel(random, start, end, MainTunnelRadius, HasChannel);
    }

    // --- Dry tunnels past the next room ---
    constexpr bool HasChannel = false;
    for (int32 i = 0; i + 2 < RoomCount; ++i)
    {
        const FFudoSampleCaveRoom& room = Rooms[i];
        const FFudoSampleCaveRoom& last = Rooms[i + 2];
        const FVector2D direction = FVector2D(last.Center - room.Center).GetSafeNormal();
        const FVector up = FVector::UpVector * DryTunnelHeight;
        const FVector start = room.Center + FVector(direction * (room.Radius * TunnelStartShare), 0.0) + up;
        const FVector end = last.Center - FVector(direction * (last.Radius * TunnelStartShare), 0.0) + up;
        AddTunnel(random, start, end, DryTunnelRadius, HasChannel);
    }

    // --- Ways in and out ---
    const FFudoSampleCaveRoom& first = Rooms[0];
    const FVector entrance = first.Center + FVector(-first.Radius * TunnelStartShare, 0.0, EntranceHeight);
    AddTunnel(random, entrance, FVector(-HalfSizeX - MainTunnelRadius, entrance.Y, entrance.Z), MainTunnelRadius, HasChannel);

    const FFudoSampleCaveRoom& last = Rooms[RoomCount - 1];
    const FVector exit = last.Center + FVector(last.Radius * TunnelStartShare, 0.0, ExitHeight);
    AddTunnel(random, exit, FVector(HalfSizeX, exit.Y, exit.Z), MainTunnelRadius, HasChannel);

    const FFudoSampleCaveRoom& largest = Rooms[LargestRoom];
    const FVector ceiling = largest.Center + FVector::UpVector * (largest.Height * TunnelStartShare);
    Tunnels.Add(FTunnel{ ceiling, FVector(ceiling.X, ceiling.Y, Top + HoleRadius), HoleRadius, HasChannel });
}

FVector FFudoSampleCaveShape::AddTunnel(FRandomStream& random, const FVector& start, const FVector& end, double radius, bool hasChannel)
{
    const FVector line = end - start;
    const FVector across = FVector::CrossProduct(FVector::UpVector, line) * TunnelBend;
    // Two waves with random sizes, which are both 0 at the ends
    const double wideBend = random.FRandRange(-1.0, 1.0);
    const double narrowBend = random.FRandRange(-0.5, 0.5);
    const auto getPoint = [&](int32 index) {
        const double share = static_cast<double>(index) / TunnelPartCount;
        const double bend = wideBend * FMath::Sin(UE_DOUBLE_PI * share) + narrowBend * FMath::Sin(2.0 * UE_DOUBLE_PI * share);
        return start + line * share + across * bend;
    };
    for (int32 i = 0; i < TunnelPartCount; ++i)
    {
        Tunnels.Add(FTunnel{ getPoint(i), getPoint(i + 1), radius, hasChannel });
    }
    const FTunnel& middlePart = Tunnels[Tunnels.Num() - 1 - TunnelPartCount / 2];
    return (middlePart.Start + middlePart.End) / 2.0 + FVector::UpVector * (radius * TunnelMiddle);
}

void FFudoSampleCaveShape::MakeDripstones(FRandomStream& random)
{
    // Left out where a tunnel has taken away the rock that it would stand on or hang from
    const auto addDripstone = [this](const FVector& base, double radius, double height) {
        const FVector root = base - FVector::UpVector * (DripstoneRoot * FMath::Sign(height));
        for (const FTunnel& tunnel : Tunnels)
        {
            if (GetTunnelDistance(tunnel.Start, tunnel.End, tunnel.Radius, root) < 0.0)
            {
                return;
            }
        }
        Dripstones.Add(FDripstone{ base, radius, height });
    };

    for (const FFudoSampleCaveRoom& room : Rooms)
    {
        const int32 count = FMath::RoundToInt32(UE_DOUBLE_PI * room.Radius * room.Radius / DripstoneArea);
        for (int32 i = 0; i < count; ++i)
        {
            // The square root spreads them evenly over the area
            const double share = FMath::Sqrt(random.FRandRange(0.02, 0.85));
            const double angle = random.FRandRange(0.0, 2.0 * UE_DOUBLE_PI);
            const FVector place = room.Center + FVector(FMath::Cos(angle), FMath::Sin(angle), 0.0) * (share * room.Radius);
            const double heightShare = FMath::Sqrt(1.0 - share * share);
            const double radius = random.FRandRange(MinDripstoneRadius, MaxDripstoneRadius);
            const double height = radius * random.FRandRange(MinDripstoneSlope, MaxDripstoneSlope);

            // Those on the floor stand under those on the ceiling, as real ones do, and some of each are missing
            const double kind = random.FRand();
            if (kind < 0.8)
            {
                addDripstone(place + FVector::UpVector * (room.Height * heightShare), radius, -height);
            }
            if (kind > 0.45)
            {
                addDripstone(place - FVector::UpVector * (room.Depth * heightShare), radius * 1.2, height * 0.7);
            }
        }

        // --- Pillars ---
        for (int32 i = 0; i < PillarsPerRoom; ++i)
        {
            const double angle = random.FRandRange(0.0, 2.0 * UE_DOUBLE_PI);
            const FVector place = room.Center + FVector(FMath::Cos(angle), FMath::Sin(angle), 0.0) * (random.FRandRange(0.45, 0.7) * room.Radius);
            const double radius = random.FRandRange(MinPillarRadius, MaxPillarRadius);
            const double height = room.Height + room.Depth;
            addDripstone(place + FVector::UpVector * room.Height, radius, -height);
            addDripstone(place - FVector::UpVector * room.Depth, radius, height);
        }
    }
}

double FFudoSampleCaveShape::GetRoughness(const FVector& position) const
{
    const FVector place = (position + NoiseOffset) * FVector(1.0, 1.0, RoughnessStretchZ);
    const double large = FMath::PerlinNoise3D(place / LargeRoughnessLength);
    const double small = FMath::PerlinNoise3D(place / SmallRoughnessLength);
    return large * LargeRoughness + small * SmallRoughness;
}

void FFudoSampleCaveShape::GetFills(const FVector2D& place, TArrayView<float> fills) const
{
    const double cellSize = (Top - Bottom) / fills.Num();

    // --- The shapes that can reach this column ---
    constexpr double Margin = MaxRoughness + RoomBlend;
    TArray<const FFudoSampleCaveRoom*, TInlineAllocator<8>> rooms;
    for (const FFudoSampleCaveRoom& room : Rooms)
    {
        if (FVector2D::Distance(place, FVector2D(room.Center)) <= room.Radius + Margin)
        {
            rooms.Add(&room);
        }
    }
    TArray<const FTunnel*, TInlineAllocator<16>> tunnels;
    for (const FTunnel& tunnel : Tunnels)
    {
        if (GetFlatLineDistance(FVector2D(tunnel.Start), FVector2D(tunnel.End), place) <= tunnel.Radius + Margin)
        {
            tunnels.Add(&tunnel);
        }
    }
    TArray<const FDripstone*, TInlineAllocator<16>> dripstones;
    for (const FDripstone& dripstone : Dripstones)
    {
        if (FVector2D::Distance(place, FVector2D(dripstone.Base))
            <= dripstone.Radius * (1.0 + DripstoneRoot / FMath::Abs(dripstone.Height)) + DripstoneBlend)
        {
            dripstones.Add(&dripstone);
        }
    }

    const double groundTop = GroundHeight + GroundRoughness * FMath::PerlinNoise2D((place + FVector2D(NoiseOffset)) / GroundRoughnessLength);
    for (int32 i = 0; i < fills.Num(); ++i)
    {
        const FVector position(place, Bottom + (i + 0.5) * cellSize);

        // --- Rooms and tunnels ---
        double distance = FarDistance;
        double roughnessShare = 1.0;
        for (const FFudoSampleCaveRoom* room : rooms)
        {
            distance = BlendMin(distance, GetRoomDistance(*room, position), RoomBlend);
        }
        for (const FTunnel* tunnel : tunnels)
        {
            distance = BlendMin(distance, GetTunnelDistance(tunnel->Start, tunnel->End, tunnel->Radius, position), RoomBlend);
            const double overFloor = position.Z - GetTunnelFloor(tunnel->Start, tunnel->End, position);
            roughnessShare = FMath::Min(roughnessShare, FMath::SmoothStep(0.0, FullRoughnessHeight, overFloor));
        }

        // --- Roughness ---
        // Left out where it cannot change whether the cell is rock, since the noise takes most of the time
        if (FMath::Abs(distance) <= MaxRoughness + cellSize)
        {
            distance += GetRoughness(position) * FMath::Lerp(FloorRoughnessShare, 1.0, roughnessShare);
        }

        // --- Dripstones ---
        for (const FDripstone* dripstone : dripstones)
        {
            const double fromBase = (position.Z - dripstone->Base.Z) * FMath::Sign(dripstone->Height);
            const double length = FMath::Abs(dripstone->Height);
            if (fromBase < -DripstoneRoot || fromBase > length)
            {
                continue;
            }
            const double radius = dripstone->Radius * (1.0 - fromBase / length);
            const double inside = radius - FVector2D::Distance(place, FVector2D(dripstone->Base));
            distance = BlendMax(distance, inside, DripstoneBlend);
        }

        // --- Channels ---
        // After the roughness and the dripstones, so nothing stands in the way of the water
        for (const FTunnel* tunnel : tunnels)
        {
            if (tunnel->HasChannel)
            {
                const FVector middle = position - FVector::UpVector * (ChannelRadius - ChannelDepth);
                distance = FMath::Min(distance, GetLineDistance(tunnel->Start, tunnel->End, middle) - ChannelRadius);
            }
        }

        // --- Under the ends of the main tunnels ---
        for (const FFudoSampleCaveRoom* room : rooms)
        {
            if (room == &Rooms[0])
            {
                continue;
            }
            const FVector2D center(room->Center);
            const FVector2D fall = center + (room->WaterStart - center) * FallShare;
            const double lip = room[-1].Center.Z - MainTunnelFall;
            const double fromMiddle = FMath::Abs(position.Z - (lip + room->OutletLevel) / 2.0) - (lip - room->OutletLevel) / 2.0;
            const double fromFall = FVector2D::Distance(place, fall) - room->Radius * FallRadiusShare;
            distance = FMath::Min(distance, FMath::Max(fromMiddle, fromFall));
        }

        // --- The outside ---
        if (place.X > WallX)
        {
            distance = FarDistance;
        }
        distance = FMath::Min(distance, groundTop - position.Z);
        fills[i] = static_cast<float>(FMath::Clamp(0.5 + distance / cellSize, 0.0, 1.0));
    }

    // A part of a cell is filled from its bottom, so it is only right on a floor.
    // Along a wall, the less filled cells would keep the water away from it
    for (int32 i = 1; i + 1 < fills.Num(); ++i)
    {
        const bool isOnFloor = fills[i - 1] >= 1.0f && fills[i + 1] <= 0.0f;
        if (fills[i] <= 0.5f && !isOnFloor)
        {
            fills[i] = 0.0f;
        }
    }
}

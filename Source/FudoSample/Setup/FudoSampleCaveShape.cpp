// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Setup/FudoSampleCaveShape.h"

// All lengths in this file are in centimeters
namespace
{
// --- Ground without the hill ---
constexpr double RiverSideHeight = 350.0;
constexpr double LowSideHeight = 0.0;
constexpr double HeightChangeStartY = -800.0;
constexpr double HeightChangeEndY = 1400.0;

// --- River ---
constexpr double RiverY = -1600.0;
constexpr double RiverHalfWidth = 300.0;
/** How far the banks of the river reach on each side, from its bed up to the ground. */
constexpr double RiverBankWidth = 100.0;
constexpr double RiverBedHeight = 150.0;
/** How much the bed falls for each centimeter toward +X. */
constexpr double RiverBedSlope = 0.015;

// --- Hill ---
constexpr double HillHeight = 1700.0;
constexpr double HillStartY = -1250.0;
constexpr double HillTopStartY = -700.0;
constexpr double HillTopEndY = 500.0;
constexpr double HillEndY = 1600.0;
constexpr double HillTopHalfX = 1200.0;
constexpr double HillHalfX = 2800.0;
constexpr double HillRoughness = 120.0;
constexpr double HillRoughnessLength = 600.0;

// --- Cave ---
/**
 * Between two cells of the wind (4 m), and more than half a cell behind the side of the hill at the height of the cave.
 * So no cell of the wind has both the air outside and the air in the cave, which would let the wind through the wall.
 */
constexpr double CaveStartY = -800.0;
constexpr double CaveHalfWidth = 600.0;
constexpr double CaveHeight = 750.0;
/** The ground that is left over the cave. */
constexpr double CaveCover = 300.0;
/** Toward +Y from here, the cave is open to the sky where the ground over it is thinner than this. */
constexpr double CaveMouthStartY = 800.0;
constexpr double CaveMouthCover = 150.0;
constexpr double CeilingRoughness = 220.0;
constexpr double CeilingRoughnessLength = 350.0;

// --- Hall ---
// The wider and higher middle of the cave, with the waterfall on its side toward +X
constexpr double HallStartY = -600.0;
constexpr double HallFullStartY = -100.0;
constexpr double HallFullEndY = 550.0;
constexpr double HallEndY = 1000.0;
constexpr double HallExtraWidthPlusX = 550.0;
constexpr double HallExtraWidthMinusX = 250.0;
constexpr double HallExtraHeight = 450.0;

// --- Floor ---
// A stream bed winds along the cave, and the floor rises from it in steps
constexpr double StreamStartHeight = 110.0;
constexpr double StreamEndHeight = 10.0;
constexpr double StreamBend = 130.0;
constexpr double StreamBendLength = 400.0;
constexpr double StreamHalfWidth = 150.0;
constexpr double LowStepHeight = 90.0;
constexpr double HighStepHeight = 140.0;
constexpr double HighStepDistance = 220.0;
constexpr double StepSlopeWidth = 70.0;
constexpr double FloorRoughness = 120.0;
constexpr double FloorRoughnessLength = 260.0;
/** Toward +Y, the floor becomes as flat as the ground outside between these. */
constexpr double FloorFlatStartY = 1000.0;
constexpr double FloorFlatEndY = 1500.0;

// --- Waterfall ---
// A ledge with a basin for the source. The water leaves it through a notch in its edge, and falls into a pool.
// The edge and the sides of the notch are between cells of 0.5 m, so they are vertical
constexpr double LedgeEdgeX = 450.0;
constexpr double LedgeStartY = -150.0;
constexpr double LedgeEndY = 600.0;
constexpr double LedgeSlopeWidth = 150.0;
constexpr double LedgeHeight = 620.0;
constexpr double BasinStartX = 550.0;
constexpr double BasinHeight = 500.0;
constexpr double BasinMargin = 100.0;
constexpr double NotchStartY = 100.0;
constexpr double NotchEndY = 350.0;
constexpr double NotchHeight = 550.0;
constexpr double PoolX = 250.0;
constexpr double PoolY = 225.0;
constexpr double PoolRadius = 320.0;
constexpr double PoolHeight = -100.0;

/** A rock that stands on the floor and hangs from the ceiling. They meet if they are high enough. */
struct FRock
{
    double X;
    double Y;
    double Radius;
    double FloorHeight;
    double CeilingHeight;
};

constexpr FRock Rocks[] = {
    { -300.0, -450.0, 260.0, 700.0, 500.0 },
    { -420.0, 150.0, 220.0, 260.0, 380.0 },
    { -250.0, 520.0, 300.0, 900.0, 700.0 },
    { 380.0, -420.0, 200.0, 200.0, 420.0 },
    { 360.0, 850.0, 240.0, 320.0, 260.0 },
    { -460.0, 1000.0, 180.0, 180.0, 120.0 },
};

double GetNoise(const FVector2D& place, double length)
{
    return FMath::PerlinNoise2D(place / length);
}

/** 1 from fullStart to fullEnd, and down to 0 at start and end. */
double GetShareBetween(double start, double fullStart, double fullEnd, double end, double value)
{
    return FMath::SmoothStep(start, fullStart, value) * (1.0 - FMath::SmoothStep(fullEnd, end, value));
}

/** How much of the hall is at a place along Y, from 0 to 1. */
double GetHallShare(double y)
{
    return GetShareBetween(HallStartY, HallFullStartY, HallFullEndY, HallEndY, y);
}

/** The floor of the cave without the rocks. */
double GetCaveFloor(const FVector2D& place)
{
    // --- Stream ---
    const double alongCave = FMath::Clamp((place.Y - CaveStartY) / (HillEndY - CaveStartY), 0.0, 1.0);
    const double stream = FMath::Lerp(StreamStartHeight, StreamEndHeight, alongCave);
    const double fromStream = FMath::Abs(place.X - StreamBend * FMath::Sin(place.Y / StreamBendLength)) - StreamHalfWidth;

    // --- Steps ---
    const double lowStep = FMath::SmoothStep(0.0, StepSlopeWidth, fromStream);
    const double highStep = FMath::SmoothStep(HighStepDistance, HighStepDistance + StepSlopeWidth, fromStream);
    const double roughness = FloorRoughness * GetNoise(place, FloorRoughnessLength);
    const double rise = FMath::Max(lowStep * (LowStepHeight + roughness) + highStep * HighStepHeight, 0.0);
    double floor = stream + rise * (1.0 - FMath::SmoothStep(FloorFlatStartY, FloorFlatEndY, place.Y));

    // --- Pool under the waterfall ---
    const double fromPool = FMath::Sqrt(FMath::Square(place.X - PoolX) + FMath::Square(place.Y - PoolY)) / PoolRadius;
    floor = FMath::Lerp(PoolHeight, floor, FMath::SmoothStep(0.5, 1.0, fromPool));

    // --- Ledge ---
    if (place.X < LedgeEdgeX)
    {
        return floor;
    }
    const double ledgeShare = GetShareBetween(LedgeStartY - LedgeSlopeWidth, LedgeStartY, LedgeEndY, LedgeEndY + LedgeSlopeWidth, place.Y);
    const bool isBasin = place.X > BasinStartX && place.Y > LedgeStartY + BasinMargin && place.Y < LedgeEndY - BasinMargin;
    const bool isNotch = place.X < BasinStartX && place.Y > NotchStartY && place.Y < NotchEndY;
    double ledge = LedgeHeight;
    if (isBasin)
    {
        ledge = BasinHeight;
    }
    else if (isNotch)
    {
        ledge = NotchHeight;
    }
    return FMath::Lerp(floor, ledge, ledgeShare);
}
} // namespace

namespace FudoSampleCaveShape
{
const FVector2D HalfSize(3200.0, 2400.0);

FFudoSampleCaveColumn GetColumn(const FVector2D& place)
{
    FFudoSampleCaveColumn column;

    // --- Ground ---
    const double lowSideShare = FMath::SmoothStep(HeightChangeStartY, HeightChangeEndY, place.Y);
    const double hillShareY = FMath::SmoothStep(HillStartY, HillTopStartY, place.Y) * (1.0 - FMath::SmoothStep(HillTopEndY, HillEndY, place.Y));
    const double hillShare = hillShareY * (1.0 - FMath::SmoothStep(HillTopHalfX, HillHalfX, FMath::Abs(place.X)));
    const double hillHeight = HillHeight + HillRoughness * GetNoise(place, HillRoughnessLength);
    const double ground = FMath::Lerp(RiverSideHeight, LowSideHeight, lowSideShare) + hillShare * hillHeight;
    const double riverBed = RiverBedHeight - RiverBedSlope * place.X;
    const double bankShare = FMath::Clamp((FMath::Abs(place.Y - RiverY) - RiverHalfWidth) / RiverBankWidth, 0.0, 1.0);
    column.GroundTop = FMath::Lerp(riverBed, ground, bankShare);

    // --- Width of the cave ---
    const double hallShare = GetHallShare(place.Y);
    const double halfWidth = CaveHalfWidth + hallShare * (place.X > 0.0 ? HallExtraWidthPlusX : HallExtraWidthMinusX);
    const double acrossCave = FMath::Abs(place.X) / halfWidth;
    if (place.Y < CaveStartY || place.Y > HillEndY || acrossCave >= 1.0)
    {
        return column;
    }

    // --- Floor and ceiling ---
    // The fourth power keeps the ceiling high up to near the walls
    const double arch = FMath::Sqrt(1.0 - FMath::Square(FMath::Square(acrossCave)));
    column.CaveFloor = GetCaveFloor(place);
    double ceiling = (CaveHeight + hallShare * HallExtraHeight) * arch + CeilingRoughness * GetNoise(place, CeilingRoughnessLength);
    for (const FRock& rock : Rocks)
    {
        const double fromRock = FMath::Sqrt(FMath::Square(place.X - rock.X) + FMath::Square(place.Y - rock.Y)) / rock.Radius;
        const double share = FMath::Square(FMath::Max(1.0 - fromRock, 0.0));
        column.CaveFloor += share * rock.FloorHeight;
        ceiling -= share * rock.CeilingHeight;
    }

    const bool isMouth = place.Y > CaveMouthStartY;
    if (isMouth && column.GroundTop < ceiling + CaveMouthCover)
    {
        // Well above the ground, so nothing is left over the cave
        column.CaveTop = FMath::Max(column.GroundTop, column.CaveFloor) + CaveMouthCover;
        return column;
    }
    column.CaveTop = FMath::Max(FMath::Min(ceiling, column.GroundTop - CaveCover), column.CaveFloor);
    return column;
}
} // namespace FudoSampleCaveShape

// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleWaterDrain.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "FudoSampleLog.h"
#include "World/FudoWater.h"
#include "World/FudoWorldSubsystem.h"

AFudoSampleWaterDrain::AFudoSampleWaterDrain()
{
    PrimaryActorTick.bCanEverTick = false;

    Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
    Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Area->SetBoxExtent(FVector(100.0, 100.0, 50.0));
    Area->ShapeColor = FColor(255, 120, 0);
    RootComponent = Area;
}

void AFudoSampleWaterDrain::BeginPlay()
{
    Super::BeginPlay();

    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    UFudoWater* water = subsystem != nullptr ? subsystem->GetWater() : nullptr;
    if (water == nullptr)
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: there is no water"), *GetName());
        return;
    }
    // Owned by this actor, so it is removed when this actor is destroyed. The function logs why if it fails
    water->AddDrain(this, Area->Bounds.GetBox());
}

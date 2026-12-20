// Copyright (c) 2026 munimaru62o
// See the LICENSE file for the license terms.

#include "Game/FudoSampleFan.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "FudoSampleLog.h"
#include "World/FudoWind.h"
#include "World/FudoWorldSubsystem.h"

AFudoSampleFan::AFudoSampleFan()
{
    PrimaryActorTick.bCanEverTick = false;

    Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
    Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Area->SetBoxExtent(FVector(200.0, 200.0, 200.0));
    Area->ShapeColor = FColor(120, 255, 120);
    RootComponent = Area;

    Direction = CreateDefaultSubobject<UArrowComponent>(TEXT("Direction"));
    Direction->SetupAttachment(Area);
    Direction->ArrowSize = 4.0f;
}

void AFudoSampleFan::BeginPlay()
{
    Super::BeginPlay();

    const UFudoWorldSubsystem* subsystem = GetWorld()->GetSubsystem<UFudoWorldSubsystem>();
    UFudoWind* wind = subsystem != nullptr ? subsystem->GetWind() : nullptr;
    if (wind == nullptr)
    {
        UE_LOG(LogFudoSample, Warning, TEXT("%s: there is no wind"), *GetName());
        return;
    }
    // Owned by this actor, so it is removed when this actor is destroyed. The function logs why if it fails
    wind->AddForce(this, Area->Bounds.GetBox(), GetActorForwardVector() * Speed, Rate);
}

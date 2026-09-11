// ADDistrictBounds.cpp - Implementation of ADDistrictBounds.
// Location: Source/ApexDrive/World/ADDistrictBounds.cpp
#include "World/ADDistrictBounds.h"

#include "Core/ADDeveloperSettings.h"
#include "Components/BoxComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Utils.h"
#include "Engine/World.h"

ADDistrictBounds::ADDistrictBounds()
{
	PrimaryActorTick.bCanEverTick = true;
	// Ticks only while the debug view is on (BeginPlay gate); default placement
	// must not tick.
	PrimaryActorTick.bStartWithTickEnabled = false;

	BoundsBox = CreateDefaultSubobject<UBoxComponent>(TEXT("BoundsBox"));
	RootComponent = BoundsBox;
	// Visual/helper volume: no collision response, queries are geometric.
	BoundsBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoundsBox->SetCollisionProfileName(TEXT("NoCollision"));
	BoundsBox->SetGenerateOverlapEvents(false);
	BoundsBox->InitBoxExtent(FVector(2500.0f, 2500.0f, 500.0f));
	BoundsBox->SetBoxExtent(FVector(2500.0f, 2500.0f, 500.0f));
}

void ADDistrictBounds::BeginPlay()
{
	Super::BeginPlay();

#if !UE_BUILD_SHIPPING
	if (const UADDeveloperSettings* Settings = GetDefault<UADDeveloperSettings>())
	{
		SetActorTickEnabled(bDrawDebug && Settings->bShowDebugOverlays);
	}
#endif
}

void ADDistrictBounds::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

#if !UE_BUILD_SHIPPING
	const FVector Center = GetCenter();
	const FVector Extent = GetExtent();

	// District boundary: cyan wire box + floating label.
	DrawDebugBox(GetWorld(), Center, Extent, FColor::Cyan, false, -1.0f, 0, 2.0f);

	FString Label = DistrictName.IsNone() ? TEXT("<unnamed district>") : DistrictName.ToString();
	DrawDebugString(GetWorld(), Center + FVector(0.f, 0.f, Extent.Z + 100.0f), Label, nullptr, FColor::Cyan, 0.0f, true);
#endif
}

bool ADDistrictBounds::IsPointInside(const FVector& WorldPoint) const
{
	if (!BoundsBox)
	{
		return false;
	}

	const FVector Local = GetActorTransform().InverseTransformPosition(WorldPoint);
	const FVector Extent = BoundsBox->GetUnscaledBoxExtent() * BoundsBox->GetComponentScale();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FVector ADDistrictBounds::GetCenter() const
{
	return BoundsBox ? BoundsBox->GetComponentLocation() : GetActorLocation();
}

FVector ADDistrictBounds::GetExtent() const
{
	return BoundsBox ? BoundsBox->GetUnscaledBoxExtent() * BoundsBox->GetComponentScale() : FVector::ZeroVector;
}

FName ADDistrictBounds::GetDistrictName() const
{
	return DistrictName;
}

ADDistrictBounds* ADDistrictBounds::FindDistrictAtPoint(const UWorld* World, const FVector& WorldPoint)
{
	// Deliberately level-iteration based: no per-district registry to maintain,
	// and the call pattern (cached by the caller) keeps it cheap for Step 7.
	if (!World)
	{
		return nullptr;
	}

	ADDistrictBounds* Best = nullptr;
	float BestDistSq = TNumericLimits<float>::Max();
	for (TActorIterator<ADDistrictBounds> It(World); It; ++It)
	{
		ADDistrictBounds* Bounds = *It;
		if (Bounds && Bounds->IsPointInside(WorldPoint))
		{
			const float DistSq = FVector::DistSquared(Bounds->GetCenter(), WorldPoint);
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Best = Bounds;
			}
		}
	}
	return Best;
}

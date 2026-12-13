#include "MCScenery.h"

#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Texture2D.h"
#include "MCImages.h"
#include "MCWorldCardWidget.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MCConfig.h"
#include "MCStyle.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	FLinearColor Col(const TCHAR* Hex) { return MCStyle::Hex(Hex); }

	// Środek kapsuły postaci stojącej na podłodze (z = 0).
	constexpr float StandZ = 92.f;

	// Paleta
	const TCHAR* const PineGreens[] = { TEXT("1F4D2B"), TEXT("24592F"), TEXT("2B6135") };
	const TCHAR* const LeafGreens[] = { TEXT("3F7D2E"), TEXT("4E9A35"), TEXT("5C8F2F"), TEXT("6BA33C") };
	const TCHAR* const FlowerColors[] = { TEXT("D7261E"), TEXT("F2C230"), TEXT("F5F5F0"), TEXT("8E44AD"), TEXT("3B5FD9"), TEXT("F28AB2") };
}

AMCScenery::AMCScenery()
{
	PrimaryActorTick.bCanEverTick = true;
	Tags.Add(FName(TEXT("MC_Otoczenie"))); // przycisk "Dźwięk otoczenia" wycisza też dźwięki tej sceny

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	CubeMesh = CubeFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	SphereMesh = SphereFinder.Object;
	ConeMesh = ConeFinder.Object;
	BaseMaterial = MaterialFinder.Object;
}

// ---------------------------------------------------------------------------
// Klocki
// ---------------------------------------------------------------------------

UMaterialInterface* AMCScenery::MaterialFor(const FLinearColor& Color)
{
	if (!BaseMaterial)
	{
		return nullptr;
	}
	const FString Key = Color.ToFColor(true).ToHex();
	if (const TObjectPtr<UMaterialInstanceDynamic>* Found = Materials.Find(Key))
	{
		return *Found;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	Materials.Add(Key, Material);
	return Material;
}

USceneComponent* AMCScenery::Pivot(const FVector& Location, const FRotator& Rotation, USceneComponent* Parent)
{
	USceneComponent* Point = NewObject<USceneComponent>(this);
	Point->SetMobility(EComponentMobility::Movable);
	Point->SetupAttachment(Parent ? Parent : Root.Get());
	Point->SetRelativeLocationAndRotation(Location, Rotation);
	Point->RegisterComponent();
	return Point;
}

UStaticMeshComponent* AMCScenery::AddShape(UStaticMesh* Mesh, const FLinearColor& Color, const FVector& Location, const FRotator& Rotation, const FVector& SizeCm, bool bCollide, USceneComponent* Parent)
{
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(this);
	Shape->SetMobility(EComponentMobility::Movable);
	Shape->SetStaticMesh(Mesh);
	Shape->SetMaterial(0, MaterialFor(Color));
	Shape->SetupAttachment(Parent ? Parent : Root.Get());
	// Kształty silnika mają 100 cm, więc skala = rozmiar / 100.
	Shape->SetRelativeTransform(FTransform(Rotation, Location, SizeCm / 100.f));
	Shape->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Shape->SetGenerateOverlapEvents(false);
	Shape->RegisterComponent();
	return Shape;
}

UStaticMeshComponent* AMCScenery::Box(const FLinearColor& Color, const FVector& Center, const FVector& SizeCm, bool bCollide, float Yaw)
{
	return AddShape(CubeMesh, Color, Center, FRotator(0.f, Yaw, 0.f), SizeCm, bCollide);
}

UStaticMeshComponent* AMCScenery::Cyl(const FLinearColor& Color, const FVector& Center, float Diameter, float Height, bool bCollide, const FRotator& Rotation)
{
	return AddShape(CylinderMesh, Color, Center, Rotation, FVector(Diameter, Diameter, Height), bCollide);
}

UStaticMeshComponent* AMCScenery::Ball(const FLinearColor& Color, const FVector& Center, const FVector& SizeCm, bool bCollide)
{
	return AddShape(SphereMesh, Color, Center, FRotator::ZeroRotator, SizeCm, bCollide);
}

UStaticMeshComponent* AMCScenery::ConeShape(const FLinearColor& Color, const FVector& Center, float Diameter, float Height)
{
	return AddShape(ConeMesh, Color, Center, FRotator::ZeroRotator, FVector(Diameter, Diameter, Height), false);
}

void AMCScenery::Light(const FVector& Location, float Lumens, float Radius, const FLinearColor& Color)
{
	UPointLightComponent* PointLight = NewObject<UPointLightComponent>(this);
	PointLight->SetMobility(EComponentMobility::Movable);
	PointLight->SetupAttachment(Root);
	PointLight->SetRelativeLocation(Location);
	PointLight->SetIntensityUnits(ELightUnits::Lumens);
	PointLight->SetIntensity(Lumens);
	PointLight->SetAttenuationRadius(Radius);
	PointLight->SetLightColor(Color);
	PointLight->SetCastShadows(false);
	PointLight->RegisterComponent();
}

bool AMCScenery::InClearArea(const FVector2D& P) const
{
	for (const FBox2D& Area : ClearAreas)
	{
		if (Area.IsInside(P))
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------
// Elementy sceny
// ---------------------------------------------------------------------------

void AMCScenery::Ground(const FLinearColor& Color, float Size)
{
	// Ziemia sięga aż do wzgórz na horyzoncie, więc nigdzie nie widać jej krawędzi.
	Box(Color, FVector(0.f, 0.f, -10.f), FVector(FMath::Max(Size, 26000.f), FMath::Max(Size, 26000.f), 20.f), true);
}

void AMCScenery::Pine(const FVector& Base, float Scale)
{
	// Pień zwężający się ku górze (dwa odcinki) i pięć pięter igliwia.
	const float H = 1000.f * Scale;
	const FLinearColor Bark = Col(Rng.FRand() < 0.5f ? TEXT("6B4226") : TEXT("7A4B2A"));
	Cyl(Bark, Base + FVector(0.f, 0.f, H * 0.25f), 50.f * Scale, H * 0.5f, true);
	Cyl(Col(TEXT("8A5530")), Base + FVector(0.f, 0.f, H * 0.7f), 32.f * Scale, H * 0.6f, false);
	const int32 Shade = Rng.RandRange(0, 2);
	for (int32 Tier = 0; Tier < 5; ++Tier)
	{
		const float T = Tier / 4.f;
		const FVector Wobble(Rng.FRandRange(-12.f, 12.f), Rng.FRandRange(-12.f, 12.f), 0.f);
		const FLinearColor Green = Col(PineGreens[(Shade + Tier) % 3]);
		ConeShape(Green, Base + Wobble * Scale + FVector(0.f, 0.f, H * (0.38f + 0.13f * Tier) + 150.f * Scale),
			FMath::Lerp(470.f, 150.f, T) * Scale, FMath::Lerp(380.f, 260.f, T) * Scale);
	}
}

void AMCScenery::Birch(const FVector& Base, float Scale)
{
	// Brzoza: biały pień z czarnymi plamami i jasna, ażurowa korona.
	const float H = 700.f * Scale;
	Cyl(Col(TEXT("EDEDE6")), Base + FVector(0.f, 0.f, H * 0.5f), 26.f * Scale, H, true);
	for (int32 I = 0; I < 9; ++I)
	{
		const float Z = Rng.FRandRange(0.08f, 0.9f) * H;
		const float Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
		const FVector Dir(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		Box(Col(TEXT("2A2A2A")), Base + Dir * 12.5f * Scale + FVector(0.f, 0.f, Z), FVector(3.f, 10.f, 3.f) * Scale, false, FMath::RadiansToDegrees(Angle) + 90.f);
	}
	const TCHAR* const BirchGreens[] = { TEXT("8DBF4A"), TEXT("A3CC5A"), TEXT("7FB043") };
	for (int32 I = 0; I < 6; ++I)
	{
		const FVector Offset(Rng.FRandRange(-90.f, 90.f), Rng.FRandRange(-90.f, 90.f), Rng.FRandRange(-60.f, 160.f));
		Ball(Col(BirchGreens[Rng.RandRange(0, 2)]), Base + (Offset + FVector(0.f, 0.f, H * 0.78f)) * Scale, FVector(190.f, 180.f, 250.f) * Scale);
	}
}

void AMCScenery::LeafTree(const FVector& Base, float Scale)
{
	const float H = 420.f * Scale;
	Cyl(Col(TEXT("6B4A2B")), Base + FVector(0.f, 0.f, H * 0.5f), 38.f * Scale, H, true);
	// Dwa konary i korona z kilku kul w różnych odcieniach zieleni.
	Cyl(Col(TEXT("6B4A2B")), Base + FVector(40.f, 0.f, H * 0.85f) * FVector(Scale, Scale, 1.f), 16.f * Scale, 160.f * Scale, false, FRotator(0.f, 0.f, 35.f));
	Cyl(Col(TEXT("6B4A2B")), Base + FVector(-35.f, 20.f, H * 0.8f) * FVector(Scale, Scale, 1.f), 14.f * Scale, 150.f * Scale, false, FRotator(-35.f, 30.f, 0.f));
	const int32 Shade = Rng.RandRange(0, 3);
	const FVector Crown = Base + FVector(0.f, 0.f, H + 110.f * Scale);
	Ball(Col(LeafGreens[Shade]), Crown, FVector(420.f, 420.f, 360.f) * Scale);
	for (int32 I = 0; I < 6; ++I)
	{
		const float Angle = I * UE_PI / 3.f + Rng.FRandRange(-0.3f, 0.3f);
		const FVector Offset(FMath::Cos(Angle) * 150.f, FMath::Sin(Angle) * 150.f, Rng.FRandRange(-90.f, 80.f));
		Ball(Col(LeafGreens[(Shade + I) % 4]), Crown + Offset * Scale, FVector(Rng.FRandRange(220.f, 300.f), Rng.FRandRange(220.f, 300.f), Rng.FRandRange(190.f, 250.f)) * Scale);
	}
}

void AMCScenery::Bush(const FVector& Base, float Scale)
{
	Ball(Col(LeafGreens[Rng.RandRange(0, 3)]), Base + FVector(0.f, 0.f, 45.f * Scale), FVector(170.f, 150.f, 100.f) * Scale);
}

void AMCScenery::Rock(const FVector& Base, float Scale)
{
	Ball(Col(Rng.FRand() < 0.5f ? TEXT("8A8A85") : TEXT("6F706B")), Base + FVector(0.f, 0.f, 15.f * Scale), FVector(120.f, 95.f, 55.f) * Scale);
}

void AMCScenery::Flowers(const FVector& Center, int32 Count, float Radius)
{
	for (int32 I = 0; I < Count; ++I)
	{
		const float Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
		const float Dist = Rng.FRandRange(0.f, Radius);
		const FVector P = Center + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		const float Stem = Rng.FRandRange(20.f, 32.f);
		Cyl(Col(TEXT("4C7A34")), P + FVector(0.f, 0.f, Stem * 0.5f), 2.f, Stem);
		Ball(Col(TEXT("4C7A34")), P + FVector(4.f, 0.f, Stem * 0.4f), FVector(9.f, 4.f, 2.f)); // listek
		const FLinearColor Petal = Col(FlowerColors[Rng.RandRange(0, 5)]);
		for (int32 K = 0; K < 5; ++K)
		{
			const float A = K * 2.f * UE_PI / 5.f;
			Ball(Petal, P + FVector(FMath::Cos(A) * 5.f, FMath::Sin(A) * 5.f, Stem + 1.f), FVector(8.f, 8.f, 3.f));
		}
		Ball(Col(TEXT("F2C230")), P + FVector(0.f, 0.f, Stem + 2.f), FVector(5.f, 5.f, 4.f));
	}
}

void AMCScenery::Bench(const FVector& Base, float Yaw)
{
	const FRotator Rot(0.f, Yaw, 0.f);
	auto At = [&](float X, float Y, float Z) { return Base + Rot.RotateVector(FVector(X, Y, Z)); };
	const FLinearColor Wood = Col(TEXT("8B5A2B"));
	const FLinearColor Metal = Col(TEXT("333333"));

	// Miejsce do siadania: tuż przed siedziskiem, przodem od oparcia (+Y ławki).
	FMCSpot Seat;
	Seat.Location = At(0.f, 62.f, 0.f);
	Seat.Location.Z = StandZ;
	Seat.Yaw = Yaw + 90.f;
	BenchSpots.Add(Seat);

	// Siedzisko i oparcie z desek, żeliwne boki.
	Box(Col(TEXT("6E4A28")), At(0.f, 0.f, 43.f), FVector(166.f, 44.f, 3.f), true, Yaw); // spód siedziska
	for (const float Y : { -15.f, 0.f, 15.f })
	{
		Box(Wood, At(0.f, Y, 47.f), FVector(172.f, 12.f, 4.f), false, Yaw);
	}
	for (const float Z : { 66.f, 84.f })
	{
		Box(Wood, At(0.f, -25.f, Z), FVector(172.f, 4.f, 12.f), false, Yaw);
	}
	for (const float X : { -72.f, 72.f })
	{
		Box(Metal, At(X, 14.f, 22.f), FVector(6.f, 6.f, 44.f), false, Yaw);
		Box(Metal, At(X, -16.f, 45.f), FVector(6.f, 6.f, 90.f), false, Yaw);
		Box(Metal, At(X, 0.f, 44.f), FVector(6.f, 44.f, 5.f), false, Yaw);
		Box(Metal, At(X, -2.f, 62.f), FVector(6.f, 30.f, 4.f), false, Yaw);
	}
}

void AMCScenery::Lamp(const FVector& Base)
{
	Cyl(Col(TEXT("2E2E2E")), Base + FVector(0.f, 0.f, 190.f), 12.f, 380.f, true);
	Ball(Col(TEXT("FFF2C0")), Base + FVector(0.f, 0.f, 395.f), FVector(40.f, 40.f, 40.f));
	Cyl(Col(TEXT("2E2E2E")), Base + FVector(0.f, 0.f, 418.f), 46.f, 6.f);
}

void AMCScenery::BirdBranch(const FVector& Base)
{
	// Do ćwiczenia "Ile ptaków siedzi na gałęzi?" - na gałęzi siedzą 3 ptaki.
	const FLinearColor Bark = Col(TEXT("5C3B1E"));
	Cyl(Bark, Base + FVector(0.f, 0.f, 125.f), 22.f, 250.f, true);
	Cyl(Bark, Base + FVector(0.f, 0.f, 235.f), 12.f, 230.f, false, FRotator(0.f, 0.f, 90.f));

	const TCHAR* const Bodies[] = { TEXT("7B4A2A"), TEXT("5A5A5A"), TEXT("8C5A33") };
	for (int32 I = 0; I < 3; ++I)
	{
		const FVector B = Base + FVector(0.f, -70.f + I * 70.f, 252.f);
		Ball(Col(Bodies[I]), B, FVector(26.f, 18.f, 20.f));
		Ball(Col(TEXT("D9643A")), B + FVector(-8.f, 0.f, -3.f), FVector(14.f, 14.f, 12.f)); // pierś
		Ball(Col(Bodies[I]), B + FVector(-12.f, 0.f, 13.f), FVector(14.f, 14.f, 14.f));     // głowa
		Ball(Col(TEXT("E8A33A")), B + FVector(-20.f, 0.f, 12.f), FVector(7.f, 5.f, 5.f));   // dziób
		Box(Col(TEXT("3A2A1F")), B + FVector(16.f, 0.f, 4.f), FVector(16.f, 9.f, 3.f));     // ogon
	}
}

void AMCScenery::Armchair(const FVector& Base, float Yaw, const FLinearColor& Color)
{
	const FRotator Rot(0.f, Yaw, 0.f);
	auto At = [&](float X, float Y, float Z) { return Base + Rot.RotateVector(FVector(X, Y, Z)); };
	Box(Color, At(0.f, 0.f, 34.f), FVector(70.f, 70.f, 22.f), true, Yaw);
	Box(Color, At(-32.f, 0.f, 80.f), FVector(14.f, 70.f, 92.f), true, Yaw);
	Box(Color, At(0.f, -38.f, 55.f), FVector(70.f, 12.f, 30.f), false, Yaw);
	Box(Color, At(0.f, 38.f, 55.f), FVector(70.f, 12.f, 30.f), false, Yaw);
	Box(Col(TEXT("3A2A1F")), At(0.f, 0.f, 11.f), FVector(64.f, 64.f, 22.f), false, Yaw);
}

void AMCScenery::Person(const FVector& SeatBase, float Yaw, const FLinearColor& Dress)
{
	// Siedząca rozmówczyni zbudowana z kształtów (zastępczy awatar).
	const FRotator Rot(0.f, Yaw, 0.f);
	auto At = [&](float X, float Y, float Z) { return SeatBase + Rot.RotateVector(FVector(X, Y, Z)); };
	const FLinearColor Skin = Col(TEXT("E7C1A1"));
	const FLinearColor Hair = Col(TEXT("C9C9C9"));
	const FLinearColor Skirt = Col(TEXT("3E4A61"));
	const FLinearColor Shoe = Col(TEXT("2B2B2B"));

	for (const float Side : { -11.f, 11.f })
	{
		Box(Skirt, At(18.f, Side, 52.f), FVector(42.f, 16.f, 15.f), false, Yaw);  // uda
		Box(Skirt, At(40.f, Side, 26.f), FVector(15.f, 15.f, 44.f), false, Yaw);  // łydki
		Box(Shoe, At(47.f, Side, 4.f), FVector(26.f, 12.f, 8.f), false, Yaw);     // buty
	}
	Cyl(Dress, At(0.f, 0.f, 84.f), 38.f, 60.f);                                   // tułów
	Ball(Dress, At(0.f, 0.f, 112.f), FVector(28.f, 46.f, 18.f));                   // ramiona
	for (const float Side : { -24.f, 24.f })
	{
		Ball(Dress, At(4.f, Side, 96.f), FVector(12.f, 12.f, 34.f));               // ręce
		Box(Dress, At(20.f, Side * 0.8f, 78.f), FVector(32.f, 10.f, 10.f), false, Yaw); // przedramiona
		Ball(Skin, At(36.f, Side * 0.7f, 78.f), FVector(10.f, 9.f, 8.f));          // dłonie
	}
	Cyl(Skin, At(0.f, 0.f, 122.f), 11.f, 10.f);                                   // szyja

	// Głowa na osobnym punkcie obrotu: delikatnie kiwa się i rozgląda (Tick).
	HeadPivot = Pivot(At(0.f, 0.f, 124.f), Rot);
	HeadBaseRotation = Rot;
	auto HeadPart = [&](const FLinearColor& C, float X, float Y, float Z, const FVector& Size)
	{
		AddShape(SphereMesh, C, FVector(X, Y, Z - 124.f), FRotator::ZeroRotator, Size, false, HeadPivot);
	};
	HeadPart(Skin, 0.f, 0.f, 137.f, FVector(22.f, 20.f, 27.f));                     // głowa
	HeadPart(Hair, -4.f, 0.f, 143.f, FVector(24.f, 23.f, 22.f));                    // włosy
	HeadPart(Hair, -10.f, 0.f, 150.f, FVector(13.f, 13.f, 13.f));                   // kok
	HeadPart(Skin, 11.f, 0.f, 135.f, FVector(4.f, 4.f, 5.f));                       // nos
	HeadPart(Col(TEXT("2B2B2B")), 10.f, -4.5f, 140.f, FVector(2.5f, 2.5f, 2.5f));  // oczy
	HeadPart(Col(TEXT("2B2B2B")), 10.f, 4.5f, 140.f, FVector(2.5f, 2.5f, 2.5f));
	HeadPart(Col(TEXT("B5524A")), 10.5f, 0.f, 129.f, FVector(2.f, 6.f, 1.5f));     // uśmiech
	for (const float Side : { -4.6f, 4.6f })                                        // okulary
	{
		AddShape(CylinderMesh, Col(TEXT("4A3A2A")), FVector(11.5f, Side, 140.f - 124.f), FRotator(90.f, 0.f, 0.f), FVector(6.5f, 6.5f, 0.6f), false, HeadPivot);
		AddShape(CylinderMesh, Col(TEXT("DDEEF5")), FVector(11.8f, Side, 140.f - 124.f), FRotator(90.f, 0.f, 0.f), FVector(5.f, 5.f, 0.4f), false, HeadPivot);
	}
	AddShape(CubeMesh, Col(TEXT("4A3A2A")), FVector(11.8f, 0.f, 140.f - 124.f), FRotator::ZeroRotator, FVector(0.6f, 3.f, 0.8f), false, HeadPivot);
}

void AMCScenery::Room(const FVector& Min, const FVector& Max, const FLinearColor& FloorColor, const FLinearColor& WallColor)
{
	const float Cx = (Min.X + Max.X) * 0.5f;
	const float Cy = (Min.Y + Max.Y) * 0.5f;
	const float Dx = Max.X - Min.X;
	const float Dy = Max.Y - Min.Y;
	const float H = Max.Z;

	Box(FloorColor, FVector(Cx, Cy, -10.f), FVector(Dx + 40.f, Dy + 40.f, 20.f), true);
	Box(WallColor, FVector(Cx, Max.Y + 10.f, H * 0.5f), FVector(Dx + 40.f, 20.f, H), true);
	Box(WallColor, FVector(Cx, Min.Y - 10.f, H * 0.5f), FVector(Dx + 40.f, 20.f, H), true);
	Box(WallColor, FVector(Max.X + 10.f, Cy, H * 0.5f), FVector(20.f, Dy, H), true);
	Box(WallColor, FVector(Min.X - 10.f, Cy, H * 0.5f), FVector(20.f, Dy, H), true);
	Box(WallColor.Desaturate(0.2f) * 1.05f, FVector(Cx, Cy, H + 10.f), FVector(Dx + 40.f, Dy + 40.f, 20.f));
	// Listwy przy podłodze
	Box(Col(TEXT("6B5440")), FVector(Cx, Max.Y - 1.f, 6.f), FVector(Dx, 4.f, 12.f));
	Box(Col(TEXT("6B5440")), FVector(Cx, Min.Y + 1.f, 6.f), FVector(Dx, 4.f, 12.f));
}

// ---------------------------------------------------------------------------
// Obrazy w muzeum: płótno 200 x 150 cm, współrzędne U (-100..100), V (-75..75)
// ---------------------------------------------------------------------------

void AMCScenery::PaintRect(const FVector& Center, const FVector& Right, const FVector& Normal, float U0, float V0, float U1, float V1, int32 Layer, const FLinearColor& Color)
{
	const float U = (U0 + U1) * 0.5f;
	const float V = (V0 + V1) * 0.5f;
	const FVector Location = Center + Right * U + FVector::UpVector * V + Normal * (4.f + Layer * 0.6f);
	const FRotator Rotation = FRotationMatrix::MakeFromXZ(Normal, FVector::UpVector).Rotator();
	AddShape(CubeMesh, Color, Location, Rotation, FVector(0.5f, FMath::Abs(U1 - U0), FMath::Abs(V1 - V0)), false);
}

void AMCScenery::PaintOval(const FVector& Center, const FVector& Right, const FVector& Normal, float U, float V, float W, float H, int32 Layer, const FLinearColor& Color)
{
	const FVector Location = Center + Right * U + FVector::UpVector * V + Normal * (4.f + Layer * 0.6f);
	const FRotator Rotation = FRotationMatrix::MakeFromXZ(Normal, FVector::UpVector).Rotator();
	AddShape(SphereMesh, Color, Location, Rotation, FVector(0.5f, W, H), false);
}

void AMCScenery::Painting(int32 Index, const FVector& Center, const FVector& Right, const FVector& Normal)
{
	const FRotator FrameRot = FRotationMatrix::MakeFromXZ(Normal, FVector::UpVector).Rotator();
	AddShape(CubeMesh, Col(TEXT("8C6A2F")), Center + Normal * 1.f, FrameRot, FVector(6.f, 232.f, 182.f), false);
	AddShape(CubeMesh, Col(TEXT("2B2B2B")), Center - FVector::UpVector * 112.f + Normal * 2.f, FrameRot, FVector(3.f, 60.f, 14.f), false);

	auto R = [&](float U0, float V0, float U1, float V1, int32 L, const TCHAR* Hex) { PaintRect(Center, Right, Normal, U0, V0, U1, V1, L, Col(Hex)); };
	auto O = [&](float U, float V, float W, float H, int32 L, const TCHAR* Hex) { PaintOval(Center, Right, Normal, U, V, W, H, L, Col(Hex)); };

	switch (Index % 3)
	{
	case 0: // Pejzaż z brzozami
		R(-100.f, 0.f, 100.f, 75.f, 0, TEXT("A9CFEA"));
		O(-50.f, 52.f, 44.f, 14.f, 1, TEXT("FFFFFF"));
		O(42.f, 60.f, 54.f, 16.f, 1, TEXT("FFFFFF"));
		R(-100.f, -6.f, 100.f, 10.f, 1, TEXT("3E6B3A"));
		R(-100.f, -75.f, 100.f, -4.f, 1, TEXT("8DBF5A"));
		R(-14.f, -75.f, 14.f, -40.f, 2, TEXT("D9C08A"));
		R(-7.f, -40.f, 7.f, -4.f, 2, TEXT("D9C08A"));
		for (const float X : { -72.f, -48.f, 46.f, 70.f })
		{
			O(X, 50.f, 36.f, 44.f, 2, TEXT("A7C957"));
			R(X - 4.f, -55.f, X + 4.f, 52.f, 3, TEXT("F2F2EE"));
			for (const float Y : { -35.f, -12.f, 14.f, 36.f })
			{
				R(X - 4.f, Y, X + 1.f, Y + 3.f, 4, TEXT("222222"));
			}
		}
		break;

	case 1: // Martwa natura z kwiatami
		R(-100.f, -75.f, 100.f, 75.f, 0, TEXT("4A3426"));
		R(-100.f, -75.f, 100.f, -25.f, 1, TEXT("7A4F2E"));
		R(-100.f, -27.f, 100.f, -23.f, 2, TEXT("5E3A20"));
		O(28.f, -2.f, 14.f, 26.f, 1, TEXT("9C5426"));
		O(0.f, -4.f, 52.f, 46.f, 2, TEXT("B5652F"));
		R(-10.f, 16.f, 10.f, 30.f, 2, TEXT("B5652F"));
		R(-24.f, 30.f, -22.f, 56.f, 2, TEXT("4C7A34"));
		R(-6.f, 30.f, -4.f, 62.f, 2, TEXT("4C7A34"));
		R(14.f, 30.f, 16.f, 58.f, 2, TEXT("4C7A34"));
		R(29.f, 30.f, 31.f, 50.f, 2, TEXT("4C7A34"));
		O(-25.f, 58.f, 18.f, 18.f, 3, TEXT("D7261E"));
		O(-5.f, 64.f, 16.f, 16.f, 3, TEXT("3B5FD9"));
		O(15.f, 60.f, 17.f, 17.f, 3, TEXT("F5F5F0"));
		O(15.f, 60.f, 6.f, 6.f, 4, TEXT("F2C230"));
		O(31.f, 52.f, 16.f, 16.f, 3, TEXT("D7261E"));
		O(-40.f, 48.f, 14.f, 14.f, 3, TEXT("3B5FD9"));
		O(-56.f, -16.f, 20.f, 20.f, 3, TEXT("C8322A"));
		O(-36.f, -18.f, 17.f, 17.f, 3, TEXT("7FB23A"));
		O(58.f, -16.f, 20.f, 20.f, 3, TEXT("C8322A"));
		break;

	default: // Widok na jezioro
		R(-100.f, 8.f, 100.f, 75.f, 0, TEXT("BFDDF2"));
		R(-100.f, 45.f, 100.f, 75.f, 1, TEXT("9EC8EA"));
		O(-40.f, 56.f, 46.f, 12.f, 2, TEXT("FFFFFF"));
		O(52.f, 48.f, 36.f, 10.f, 2, TEXT("FFFFFF"));
		R(-100.f, 4.f, 100.f, 16.f, 1, TEXT("2F5A35"));
		for (float U = -90.f; U <= 90.f; U += 18.f)
		{
			O(U, 17.f, 22.f, 18.f, 1, TEXT("2F5A35"));
		}
		R(-100.f, -46.f, 100.f, 6.f, 1, TEXT("4D8FC4"));
		R(-62.f, -12.f, -20.f, -10.f, 2, TEXT("A9D3F0"));
		R(8.f, -28.f, 62.f, -26.f, 2, TEXT("A9D3F0"));
		R(-10.f, -22.f, 32.f, -15.f, 3, TEXT("7A4E2D"));
		R(9.f, -15.f, 11.f, 8.f, 3, TEXT("5A3A20"));
		O(18.f, -4.f, 12.f, 20.f, 3, TEXT("F5F5F0"));
		R(-100.f, -75.f, 100.f, -44.f, 1, TEXT("6E9F4A"));
		break;
	}
}

// ---------------------------------------------------------------------------
// Sceny
// ---------------------------------------------------------------------------

FMCSpot AMCScenery::Build(FName InSceneId)
{
	SceneId = InSceneId;
	Rng.Initialize(1201); // ta sama scena przy każdym uruchomieniu
	ClearAreas.Reset();
	PaintingSpots.Reset();
	PaintingCloseSpots.Reset();
	BenchSpots.Reset();
	PathSegments.Reset();
	Flyers.Reset();
	Bobbers.Reset();
	Drifters.Reset();
	Droplets.Reset();
	Walkers.Reset();
	HeadPivot = nullptr;
	ClockHour = ClockMinute = ClockSecond = nullptr;

	const FString Id = InSceneId.ToString();
	if (Id == TEXT("start"))       { return BuildGarden(); }
	if (Id == TEXT("park"))        { return BuildPark(); }
	if (Id == TEXT("jezioro"))     { return BuildLake(); }
	if (Id == TEXT("muzeum"))      { return BuildMuseum(); }
	if (Id == TEXT("poczekalnia")) { return BuildLounge(); }
	return BuildForest();
}

bool AMCScenery::FindPathSpot(const FVector& From, float CurrentYaw, FMCSpot& OutSpot) const
{
	double Best = TNumericLimits<double>::Max();
	bool bFound = false;
	const FVector From2D(From.X, From.Y, 0.0);
	for (const TPair<FVector, FVector>& Segment : PathSegments)
	{
		const FVector Closest = FMath::ClosestPointOnSegment(From2D, Segment.Key, Segment.Value);
		const double Distance = FVector::Dist2D(From2D, Closest);
		if (Distance < Best)
		{
			Best = Distance;
			bFound = true;
			const float Along = static_cast<float>((Segment.Value - Segment.Key).Rotation().Yaw);
			const float Back = Along + 180.f;
			const bool bForward = FMath::Abs(FRotator::NormalizeAxis(Along - CurrentYaw)) <= FMath::Abs(FRotator::NormalizeAxis(Back - CurrentYaw));
			OutSpot.Location = FVector(Closest.X, Closest.Y, StandZ);
			OutSpot.Yaw = static_cast<float>(FRotator::NormalizeAxis(bForward ? Along : Back));
		}
	}
	return bFound;
}

bool AMCScenery::FindBench(const FVector& From, float MaxDistance, FMCSpot& OutSpot) const
{
	float Best = MaxDistance;
	bool bFound = false;
	for (const FMCSpot& Spot : BenchSpots)
	{
		const float Distance = static_cast<float>(FVector::Dist2D(From, Spot.Location));
		if (Distance <= Best)
		{
			Best = Distance;
			OutSpot = Spot;
			bFound = true;
		}
	}
	return bFound;
}

FMCSpot AMCScenery::GetPaintingSpot(int32 Index, bool bClose) const
{
	const TArray<FMCSpot>& Spots = bClose ? PaintingCloseSpots : PaintingSpots;
	if (Spots.Num() == 0)
	{
		return FMCSpot();
	}
	return Spots[FMath::Clamp(Index, 0, Spots.Num() - 1)];
}

FMCSpot AMCScenery::BuildGarden()
{
	Ground(Col(TEXT("5E8C3A")), 9000.f);
	Box(Col(TEXT("CDBB95")), FVector(700.f, 0.f, 1.f), FVector(1800.f, 200.f, 2.f));
	ClearAreas.Add(FBox2D(FVector2D(-600.f, -500.f), FVector2D(1700.f, 500.f)));

	Bench(FVector(800.f, 230.f, 0.f), 180.f);
	Bench(FVector(800.f, -230.f, 0.f), 0.f);
	Flowers(FVector(500.f, 320.f, 0.f), 30, 120.f);
	Flowers(FVector(1100.f, -330.f, 0.f), 30, 120.f);
	Flowers(FVector(1300.f, 300.f, 0.f), 20, 90.f);

	int32 Placed = 0;
	while (Placed < 22)
	{
		const FVector2D P(Rng.FRandRange(-3500.f, 3500.f), Rng.FRandRange(-3500.f, 3500.f));
		if (InClearArea(P) || P.Size() < 700.f)
		{
			continue;
		}
		if (Placed % 3 == 0) { Birch(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.2f)); }
		else                 { LeafTree(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.3f)); }
		++Placed;
	}
	for (int32 I = 0; I < 14; ++I)
	{
		const FVector2D P(Rng.FRandRange(-2500.f, 2500.f), Rng.FRandRange(-2500.f, 2500.f));
		if (!InClearArea(P) && P.Size() > 500.f)
		{
			Bush(FVector(P, 0.f), Rng.FRandRange(0.7f, 1.2f));
		}
	}

	Grass(260, 3000.f);
	GroundPatches(40, 4500.f, Col(TEXT("5E8C3A")));
	Hills(30, 10000.f);
	Clouds(12);
	for (int32 I = 0; I < 4; ++I)
	{
		FlyingBird(FVector(1500.f, 0.f, 0.f), Rng.FRandRange(1200.f, 2600.f), Rng.FRandRange(1000.f, 1800.f));
	}
	Butterfly(FVector(500.f, 320.f, 0.f));
	Butterfly(FVector(520.f, 300.f, 0.f));
	Butterfly(FVector(1100.f, -330.f, 0.f));
	Butterfly(FVector(1300.f, 300.f, 0.f));
	AddPath(FVector(-400.f, 0.f, 0.f), FVector(1600.f, 0.f, 0.f));

	// Spacerowiczka z psem na alejce i wiewiórka przy kwiatach.
	{
		const int32 Lady = Pedestrian({ FVector(1500.f, -78.f, 0.f), FVector(-400.f, -78.f, 0.f) }, 0,
			Col(TEXT("7C3A5E")), Col(TEXT("3A3A48")), Col(TEXT("D9D4CC")), false, 70.f);
		SetPauses(Lady, 2.f, 5.f);
		Dog(Lady, Col(TEXT("C8A06A")));
		Squirrel(FVector(1250.f, 650.f, 0.f), 220.f);
	}
	StartAmbient(TEXT("ogrod"));

	FMCSpot Spot;
	Spot.Location = FVector(0.f, 0.f, StandZ);
	return Spot;
}

FMCSpot AMCScenery::BuildForest()
{
	Ground(Col(TEXT("4A5A35")), 12000.f);
	Box(Col(TEXT("9C8558")), FVector(2600.f, 0.f, 1.f), FVector(6000.f, 260.f, 2.f));
	ClearAreas.Add(FBox2D(FVector2D(-600.f, -380.f), FVector2D(6000.f, 380.f)));
	ClearAreas.Add(FBox2D(FVector2D(-600.f, -600.f), FVector2D(600.f, 600.f)));
	ClearAreas.Add(FBox2D(FVector2D(1900.f, 750.f), FVector2D(3700.f, 2000.f))); // polana z sarnami

	// Pierwsze drzewo przy ścieżce to sosna (ćwiczenie pamięci), dalej ptaki na gałęzi (ćwiczenie uwagi).
	Pine(FVector(380.f, 460.f, 0.f), 1.1f);
	BirdBranch(FVector(750.f, -300.f, 0.f));
	Cyl(Col(TEXT("6B4226")), FVector(1600.f, 450.f, 20.f), 40.f, 300.f, true, FRotator(0.f, 20.f, 90.f)); // przewrócony pień
	// Ławki przy leśnej ścieżce ("usiądź na ławce").
	Bench(FVector(1100.f, 260.f, 0.f), 180.f);
	Bench(FVector(2600.f, -260.f, 0.f), 0.f);
	Bench(FVector(4200.f, 260.f, 0.f), 180.f);

	int32 Placed = 0;
	int32 Tries = 0;
	while (Placed < 150 && Tries++ < 4000)
	{
		const FVector2D P(Rng.FRandRange(-5500.f, 5500.f), Rng.FRandRange(-5500.f, 5500.f));
		if (InClearArea(P))
		{
			continue;
		}
		if (Placed % 9 == 0) { Birch(FVector(P, 0.f), Rng.FRandRange(0.9f, 1.2f)); }
		else                 { Pine(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.35f)); }
		++Placed;
	}
	for (int32 I = 0; I < 70; ++I)
	{
		const FVector2D P(Rng.FRandRange(-4000.f, 6000.f), Rng.FRandRange(-4000.f, 4000.f));
		if (InClearArea(P))
		{
			continue;
		}
		if (I % 3 == 0) { Rock(FVector(P, 0.f), Rng.FRandRange(0.6f, 1.6f)); }
		else            { Bush(FVector(P, 0.f), Rng.FRandRange(0.5f, 1.0f)); }
	}

	Grass(220, 2500.f);
	GroundPatches(40, 5000.f, Col(TEXT("4A5A35")));
	Hills(30, 10000.f);
	Clouds(10);
	for (int32 I = 0; I < 3; ++I)
	{
		FlyingBird(FVector(2500.f, 0.f, 0.f), Rng.FRandRange(1500.f, 3000.f), Rng.FRandRange(1500.f, 2200.f));
	}
	Butterfly(FVector(1200.f, -200.f, 0.f));
	AddPath(FVector(-600.f, 0.f, 0.f), FVector(5600.f, 0.f, 0.f));

	// Sarny na polanie, turysta na ścieżce, wiewiórki przy drzewach.
	{
		const TArray<FVector> Meadow = { FVector(2200.f, 1150.f, 0.f), FVector(2900.f, 1500.f, 0.f), FVector(3350.f, 1150.f, 0.f), FVector(2650.f, 950.f, 0.f) };
		SetPauses(Deer(Meadow, 0, true), 6.f, 14.f);
		SetPauses(Deer(Meadow, 2, false), 5.f, 12.f);
		const int32 Hiker = Pedestrian({ FVector(5200.f, 85.f, 0.f), FVector(-300.f, 85.f, 0.f) }, 0,
			Col(TEXT("2F5D3A")), Col(TEXT("4B4237")), Col(TEXT("6B4F3A")), true, 75.f);
		SetPauses(Hiker, 3.f, 8.f);
		Squirrel(FVector(900.f, 520.f, 0.f), 180.f);
		Squirrel(FVector(2100.f, -520.f, 0.f), 200.f);
	}
	StartAmbient(TEXT("las"));

	FMCSpot Spot;
	Spot.Location = FVector(0.f, 0.f, StandZ);
	return Spot;
}

FMCSpot AMCScenery::BuildPark()
{
	Ground(Col(TEXT("5E8C3A")), 12000.f);
	const FLinearColor Gravel = Col(TEXT("CDBB95"));
	Box(Gravel, FVector(500.f, 0.f, 1.f), FVector(7000.f, 320.f, 2.f));
	Box(Gravel, FVector(1500.f, 0.f, 1.f), FVector(320.f, 6000.f, 2.f));
	ClearAreas.Add(FBox2D(FVector2D(-3000.f, -420.f), FVector2D(4000.f, 420.f)));
	ClearAreas.Add(FBox2D(FVector2D(1080.f, -3000.f), FVector2D(1920.f, 3000.f)));
	ClearAreas.Add(FBox2D(FVector2D(-600.f, -700.f), FVector2D(600.f, 700.f)));

	// Fontanna na skrzyżowaniu alejek
	const FLinearColor Stone = Col(TEXT("9E9E9E"));
	Cyl(Stone, FVector(1500.f, 0.f, 30.f), 560.f, 60.f, true);
	Cyl(Col(TEXT("4A90C2")), FVector(1500.f, 0.f, 58.f), 500.f, 6.f);
	Cyl(Stone, FVector(1500.f, 0.f, 120.f), 60.f, 140.f);
	Cyl(Stone, FVector(1500.f, 0.f, 190.f), 170.f, 18.f);
	Cyl(Col(TEXT("7DB7E0")), FVector(1500.f, 0.f, 200.f), 140.f, 4.f);

	for (const float X : { 400.f, 900.f, 2200.f, 2800.f })
	{
		Bench(FVector(X, 250.f, 0.f), 180.f);
		Bench(FVector(X + 250.f, -250.f, 0.f), 0.f);
		Flowers(FVector(X - 130.f, 330.f, 0.f), 14, 50.f);
	}
	for (float X = 0.f; X <= 3500.f; X += 700.f)
	{
		Lamp(FVector(X + 350.f, -220.f, 0.f));
		Lamp(FVector(X, 220.f, 0.f));
	}

	Pine(FVector(480.f, 560.f, 0.f), 1.0f);
	BirdBranch(FVector(700.f, -520.f, 0.f));

	int32 Placed = 0;
	int32 Tries = 0;
	while (Placed < 45 && Tries++ < 3000)
	{
		const FVector2D P(Rng.FRandRange(-3000.f, 4500.f), Rng.FRandRange(-4000.f, 4000.f));
		if (InClearArea(P))
		{
			continue;
		}
		if (Placed % 4 == 0) { Birch(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.2f)); }
		else                 { LeafTree(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.4f)); }
		++Placed;
	}
	for (int32 I = 0; I < 30; ++I)
	{
		const FVector2D P(Rng.FRandRange(-2500.f, 4000.f), Rng.FRandRange(-3000.f, 3000.f));
		if (!InClearArea(P))
		{
			Bush(FVector(P, 0.f), Rng.FRandRange(0.6f, 1.1f));
		}
	}

	Grass(240, 3000.f);
	GroundPatches(40, 5000.f, Col(TEXT("5E8C3A")));
	Hills(30, 10000.f);
	Clouds(12);
	FountainDrops(FVector(1500.f, 0.f, 202.f), 14);
	for (int32 I = 0; I < 4; ++I)
	{
		FlyingBird(FVector(1500.f, 0.f, 0.f), Rng.FRandRange(1200.f, 2800.f), Rng.FRandRange(1100.f, 1900.f));
	}
	for (const float X : { 270.f, 1020.f, 2070.f, 2670.f })
	{
		Butterfly(FVector(X, 330.f, 0.f));
	}
	// Alejki (z przerwą na fontannę).
	AddPath(FVector(-3000.f, 0.f, 0.f), FVector(1150.f, 0.f, 0.f));
	AddPath(FVector(1850.f, 0.f, 0.f), FVector(4000.f, 0.f, 0.f));
	AddPath(FVector(1500.f, -3000.f, 0.f), FVector(1500.f, -350.f, 0.f));
	AddPath(FVector(1500.f, 350.f, 0.f), FVector(1500.f, 3000.f, 0.f));

	// Spacerowicze w alejkach (omijają fontannę), pan z psem, wiewiórka przy sośnie.
	{
		const int32 ParkA = Pedestrian({ FVector(900.f, -85.f, 0.f), FVector(-1600.f, -85.f, 0.f) }, 0,
			Col(TEXT("1E3A8A")), Col(TEXT("374151")), Col(TEXT("E5E7EB")), true, 65.f);
		SetPauses(ParkA, 2.f, 6.f);
		const int32 ParkB = Pedestrian({ FVector(2150.f, 90.f, 0.f), FVector(3900.f, 90.f, 0.f) }, 1,
			Col(TEXT("6B4226")), Col(TEXT("1F2937")), Col(TEXT("9CA3AF")), true, 70.f);
		SetPauses(ParkB, 2.f, 5.f);
		Dog(ParkB, Col(TEXT("2B2B2B")));
		const int32 ParkC = Pedestrian({ FVector(1590.f, 650.f, 0.f), FVector(1590.f, 2900.f, 0.f) }, 0,
			Col(TEXT("B45309")), Col(TEXT("44403C")), Col(TEXT("78350F")), false, 75.f);
		SetPauses(ParkC, 1.f, 4.f);
		const int32 ParkD = Pedestrian({ FVector(1410.f, -2900.f, 0.f), FVector(1410.f, -650.f, 0.f) }, 0,
			Col(TEXT("BE185D")), Col(TEXT("27272A")), Col(TEXT("F5F5F4")), false, 55.f);
		SetPauses(ParkD, 3.f, 7.f);
		Squirrel(FVector(520.f, 650.f, 0.f), 150.f);
	}
	StartAmbient(TEXT("park"));

	FMCSpot Spot;
	Spot.Location = FVector(0.f, 0.f, StandZ);
	return Spot;
}

FMCSpot AMCScenery::BuildLake()
{
	Ground(Col(TEXT("5A8A3C")), 14000.f);
	const FVector Lake(2600.f, 0.f, 0.f);
	const float Radius = 1800.f;
	Cyl(Col(TEXT("D8C48E")), Lake + FVector(0.f, 0.f, 2.f), Radius * 2.f + 320.f, 4.f);
	Cyl(Col(TEXT("3C7FB0")), Lake + FVector(0.f, 0.f, 5.f), Radius * 2.f, 4.f);
	// Niewidzialna ściana, żeby nie wejść do wody
	if (UStaticMeshComponent* Wall = Cyl(Col(TEXT("3C7FB0")), Lake + FVector(0.f, 0.f, 150.f), Radius * 2.f - 160.f, 300.f, true))
	{
		Wall->SetHiddenInGame(true);
	}

	// Pomost i łódka
	const FLinearColor Wood = Col(TEXT("8B6B4A"));
	Box(Wood, FVector(1150.f, -380.f, 22.f), FVector(900.f, 200.f, 12.f));
	for (float X = 800.f; X <= 1550.f; X += 250.f)
	{
		Cyl(Col(TEXT("5C4630")), FVector(X, -470.f, 10.f), 14.f, 40.f);
		Cyl(Col(TEXT("5C4630")), FVector(X, -290.f, 10.f), 14.f, 40.f);
	}
	{
		USceneComponent* Boat = Pivot(FVector(1700.f, 320.f, 22.f), FRotator(0.f, 15.f, 0.f));
		AddShape(CubeMesh, Col(TEXT("7A4E2D")), FVector::ZeroVector, FRotator::ZeroRotator, FVector(360.f, 130.f, 40.f), false, Boat);
		AddShape(CubeMesh, Col(TEXT("A57A52")), FVector(0.f, 0.f, 18.f), FRotator::ZeroRotator, FVector(320.f, 100.f, 6.f), false, Boat);
		AddShape(CubeMesh, Col(TEXT("5C4630")), FVector(-40.f, 0.f, 26.f), FRotator::ZeroRotator, FVector(20.f, 110.f, 6.f), false, Boat);
		FMCBobber Bob;
		Bob.Comp = Boat;
		Bob.BaseLocation = FVector(1700.f, 320.f, 22.f);
		Bob.BaseRotation = FRotator(0.f, 15.f, 0.f);
		Bob.Lift = 3.f;
		Bob.RollDeg = 3.f;
		Bob.Hz = 0.22f;
		Bobbers.Add(Bob);
	}

	// Trzcina przy brzegu
	for (int32 I = 0; I < 60; ++I)
	{
		const float Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
		if (FMath::Abs(FMath::Sin(Angle)) < 0.3f && FMath::Cos(Angle) < 0.f)
		{
			continue; // wolny brzeg na wprost miejsca startu
		}
		const float Dist = Radius + Rng.FRandRange(-40.f, 60.f);
		const FVector P = Lake + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.f);
		Cyl(Col(TEXT("6E8B3D")), P + FVector(0.f, 0.f, 60.f), 4.f, 120.f);
	}

	ClearAreas.Add(FBox2D(FVector2D(-700.f, -600.f), FVector2D(900.f, 600.f)));
	Pine(FVector(300.f, 520.f, 0.f), 1.0f);
	BirdBranch(FVector(380.f, -480.f, 0.f));
	Bench(FVector(450.f, 260.f, 0.f), -90.f);

	int32 Placed = 0;
	int32 Tries = 0;
	while (Placed < 90 && Tries++ < 3000)
	{
		const float Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
		const float Dist = Rng.FRandRange(Radius + 500.f, Radius + 3200.f);
		const FVector2D P(Lake.X + FMath::Cos(Angle) * Dist, Lake.Y + FMath::Sin(Angle) * Dist);
		if (InClearArea(P))
		{
			continue;
		}
		const float Kind = Rng.FRand();
		if (Kind < 0.5f)       { Pine(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.3f)); }
		else if (Kind < 0.75f) { Birch(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.2f)); }
		else                   { LeafTree(FVector(P, 0.f), Rng.FRandRange(0.8f, 1.3f)); }
		++Placed;
	}

	ClearAreas.Add(FBox2D(FVector2D(Lake.X - Radius - 200.f, Lake.Y - Radius - 200.f), FVector2D(Lake.X + Radius + 200.f, Lake.Y + Radius + 200.f)));
	Grass(200, 2500.f);
	GroundPatches(30, 5000.f, Col(TEXT("5A8A3C")));
	Hills(30, 10000.f);
	Clouds(12);
	WaterSparkles(Lake + FVector(0.f, 0.f, 8.f), Radius - 150.f, 26);
	for (int32 I = 0; I < 5; ++I)
	{
		Duck(Lake + FVector(0.f, 0.f, 7.f), Rng.FRandRange(500.f, 1400.f), I % 2 == 0);
	}
	for (int32 I = 0; I < 5; ++I)
	{
		FlyingBird(Lake, Rng.FRandRange(800.f, 1800.f), Rng.FRandRange(700.f, 1400.f));
	}
	Butterfly(FVector(450.f, 380.f, 0.f));
	// Spacer brzegiem jeziora tam i z powrotem (para z psem).
	{
		TArray<FVector> Shore;
		for (const float Deg : { 125.f, 150.f, 172.f, 195.f, 218.f, 240.f })
		{
			const float Rad = FMath::DegreesToRadians(Deg);
			Shore.Add(Lake + FVector(FMath::Cos(Rad) * 2150.f, FMath::Sin(Rad) * 2150.f, 0.f));
		}
		for (int32 ShoreIdx = Shore.Num() - 2; ShoreIdx > 0; --ShoreIdx)
		{
			const FVector BackPoint = Shore[ShoreIdx]; // kopia: Add może przenieść tablicę w pamięci
			Shore.Add(BackPoint);
		}
		// Ścieżka: od miejsca startu do brzegu i dalej brzegiem.
		AddPath(FVector(-300.f, 0.f, 0.f), Shore[2]);
		for (int32 SegIdx = 0; SegIdx + 1 < 6; ++SegIdx)
		{
			AddPath(Shore[SegIdx], Shore[SegIdx + 1]);
		}
		const int32 Man = Pedestrian(Shore, 0, Col(TEXT("4B5563")), Col(TEXT("1F2937")), Col(TEXT("D1D5DB")), true, 60.f);
		const int32 Woman = Pedestrian(Shore, 5, Col(TEXT("0F766E")), Col(TEXT("374151")), Col(TEXT("B45309")), false, 60.f);
		SetPauses(Man, 1.f, 4.f);
		SetPauses(Woman, 1.f, 4.f);
		Dog(Man, Col(TEXT("E5D3B3")));
	}
	StartAmbient(TEXT("jezioro"));

	FMCSpot Spot;
	Spot.Location = FVector(0.f, 0.f, StandZ);
	return Spot;
}

FMCSpot AMCScenery::BuildMuseum()
{
	Room(FVector(-500.f, -600.f, 0.f), FVector(1700.f, 600.f, 420.f), Col(TEXT("8B6B4A")), Col(TEXT("EFE6D2")));
	// Ciemniejszy pas ściany za obrazami i listwa - jak w prawdziwej galerii.
	Box(Col(TEXT("7A2E2E")), FVector(600.f, 598.5f, 190.f), FVector(2200.f, 2.f, 300.f));
	Box(Col(TEXT("7A2E2E")), FVector(600.f, -598.5f, 190.f), FVector(2200.f, 2.f, 300.f));
	Box(Col(TEXT("C9B48A")), FVector(600.f, 597.f, 342.f), FVector(2200.f, 4.f, 6.f));
	Box(Col(TEXT("C9B48A")), FVector(600.f, -597.f, 342.f), FVector(2200.f, 4.f, 6.f));

	const TArray<TSharedPtr<FJsonObject>> Items = FMCConfig::Get().ObjArray(TEXT("muzeum.eksponaty"));
	const int32 Count = FMath::Clamp(Items.Num(), 1, 6);
	for (int32 I = 0; I < Count; ++I)
	{
		const bool bNorth = I < 3;
		const float X = (I % 3) * 600.f;
		// Obrazy na ścianie +Y (patrzymy w +Y, "prawo" widza to -X), potem na ścianie -Y.
		const FVector Center(X, bNorth ? 594.f : -594.f, 185.f);
		const FVector Right = bNorth ? FVector(-1.f, 0.f, 0.f) : FVector(1.f, 0.f, 0.f);
		const FVector Normal = bNorth ? FVector(0.f, -1.f, 0.f) : FVector(0.f, 1.f, 0.f);
		const FRotator FrameRot = FRotationMatrix::MakeFromXZ(Normal, FVector::UpVector).Rotator();

		const TSharedPtr<FJsonObject> Item = Items.IsValidIndex(I) ? Items[I] : nullptr;
		FString File = FMCConfig::ObjStr(Item, TEXT("plik"));
		if (File.IsEmpty())
		{
			File = FMCConfig::ObjStr(Item, TEXT("tekstura"));
		}
		UTexture2D* Texture = MCImages::Load(File);

		float Width = 200.f;
		float Height = 150.f;
		if (Texture && Texture->GetSizeY() > 0)
		{
			// Prawdziwy obraz: zachowujemy proporcje, najdłuższy bok ok. 2,4 m.
			const float Aspect = static_cast<float>(Texture->GetSizeX()) / Texture->GetSizeY();
			Width = 240.f;
			Height = Width / Aspect;
			if (Height > 200.f)
			{
				Height = 200.f;
				Width = Height * Aspect;
			}
			AddShape(CubeMesh, Col(TEXT("A9822F")), Center + Normal * 1.f, FrameRot, FVector(8.f, Width + 28.f, Height + 28.f), false);
			AddShape(CubeMesh, Col(TEXT("6B4E1E")), Center + Normal * 3.f, FrameRot, FVector(6.f, Width + 10.f, Height + 10.f), false);
			if (UWidgetComponent* Canvas = WorldCard(Center + Normal * 6.5f, Normal, Width, Height, 1400.f, true))
			{
				if (UMCWorldCardWidget* Card = Cast<UMCWorldCardWidget>(Canvas->GetUserWidgetObject()))
				{
					Card->ShowImage(Texture);
				}
			}
		}
		else
		{
			// Brak pliku: obraz złożony z kształtów (jak wcześniej).
			Painting(I, Center, Right, Normal);
		}

		// Tabliczka: tytuł, autor, rok
		const FString Title = FMCConfig::ObjStr(Item, TEXT("tytul"));
		const FString Author = FMCConfig::ObjStr(Item, TEXT("autor"));
		const FString Year = FMCConfig::ObjStr(Item, TEXT("rok"));
		if (!Title.IsEmpty())
		{
			if (UWidgetComponent* Plate = WorldCard(Center - FVector::UpVector * (Height * 0.5f + 42.f) + Normal * 3.f, Normal, 90.f, 28.f, 720.f, false))
			{
				if (UMCWorldCardWidget* Card = Cast<UMCWorldCardWidget>(Plate->GetUserWidgetObject()))
				{
					Card->ShowCard(FText::FromString(Title), FText::FromString(Author + (Year.IsEmpty() ? FString() : TEXT(", ") + Year)));
				}
			}
		}

		RopeBarrier(Center + Normal * 110.f - FVector(0.f, 0.f, Center.Z), Right, 150.f);
		Light(FVector(X, bNorth ? 360.f : -360.f, 390.f), 3000.f, 900.f, Col(TEXT("FFF1D6")));

		FMCSpot Far;
		Far.Location = FVector(X, bNorth ? 250.f : -250.f, StandZ);
		Far.Yaw = bNorth ? 90.f : -90.f;
		PaintingSpots.Add(Far);
		FMCSpot Close = Far;
		Close.Location.Y = bNorth ? 410.f : -410.f;
		PaintingCloseSpots.Add(Close);
	}
	Light(FVector(600.f, 0.f, 400.f), 4000.f, 1600.f, Col(TEXT("FFF5E6")));
	Bench(FVector(300.f, 0.f, 0.f), 0.f);
	Bench(FVector(900.f, 0.f, 0.f), 180.f);
	Cyl(Col(TEXT("B5835A")), FVector(1500.f, 450.f, 50.f), 50.f, 100.f, true);
	Ball(Col(TEXT("3F7D2E")), FVector(1500.f, 450.f, 140.f), FVector(110.f, 110.f, 120.f));
	Cyl(Col(TEXT("B5835A")), FVector(-350.f, -450.f, 50.f), 50.f, 100.f, true);
	Ball(Col(TEXT("4E8A3A")), FVector(-350.f, -450.f, 140.f), FVector(110.f, 110.f, 120.f));
	Cyl(Col(TEXT("7A2E2E")), FVector(600.f, 0.f, 0.6f), 1100.f, 1.f); // chodnik
	// Zwiedzający: podchodzą do obrazów i chwilę przy nich stoją.
	{
		const TArray<FVector> Tour = {
			// Stają z boku obrazu, żeby nie zasłaniać go użytkownikowi.
			FVector(1385.f, 330.f, 0.f), FVector(785.f, 340.f, 0.f), FVector(185.f, 330.f, 0.f),
			FVector(-185.f, -330.f, 0.f), FVector(415.f, -340.f, 0.f), FVector(1015.f, -330.f, 0.f) };
		for (int32 VisitorIdx = 0; VisitorIdx < 2; ++VisitorIdx)
		{
			const int32 Visitor = VisitorIdx == 0
				? Pedestrian(Tour, 0, Col(TEXT("3F3F46")), Col(TEXT("27272A")), Col(TEXT("E7E5E4")), false, 45.f)
				: Pedestrian(Tour, 3, Col(TEXT("7F1D1D")), Col(TEXT("292524")), Col(TEXT("57534E")), true, 45.f);
			SetPauses(Visitor, 7.f, 13.f);
			for (int32 PointIdx = 0; PointIdx < Tour.Num(); ++PointIdx)
			{
				Walkers[Visitor].FaceYaw[PointIdx] = Tour[PointIdx].Y > 0.f ? 90.f : -90.f;
			}
			Walkers[Visitor].PersonalSpace = 150.f;
		}
	}
	StartAmbient(TEXT("muzeum"));

	return PaintingSpots.Num() > 0 ? PaintingSpots[0] : FMCSpot();
}

FMCSpot AMCScenery::BuildLounge()
{
	Room(FVector(-450.f, -400.f, 0.f), FVector(450.f, 400.f, 300.f), Col(TEXT("8A6A55")), Col(TEXT("EADBC4")));
	Light(FVector(0.f, 0.f, 270.f), 4500.f, 1200.f, Col(TEXT("FFE9C7")));
	Light(FVector(300.f, -250.f, 240.f), 1500.f, 800.f, Col(TEXT("FFE9C7")));

	Cyl(Col(TEXT("B5835A")), FVector(0.f, 0.f, 1.f), 420.f, 2.f);          // dywan
	Cyl(Col(TEXT("7A4F2E")), FVector(0.f, 0.f, 27.f), 90.f, 54.f, true);  // stolik
	Cyl(Col(TEXT("F5F5F0")), FVector(-15.f, 12.f, 58.f), 10.f, 8.f);     // filiżanki
	Cyl(Col(TEXT("F5F5F0")), FVector(20.f, -14.f, 58.f), 10.f, 8.f);

	// Rozmówczyni w fotelu naprzeciwko
	Armchair(FVector(185.f, 0.f, 0.f), 180.f, Col(TEXT("6B8E5A")));
	Person(FVector(178.f, 0.f, 45.f), 180.f, Col(TEXT("7B4F8C")));

	// Okno, obraz, regał, roślina
	Box(Col(TEXT("BFE3F7")), FVector(448.f, 0.f, 175.f), FVector(4.f, 220.f, 140.f));
	Box(Col(TEXT("F5F1E8")), FVector(447.f, 0.f, 175.f), FVector(2.f, 6.f, 140.f));
	Box(Col(TEXT("F5F1E8")), FVector(446.f, 0.f, 103.f), FVector(10.f, 240.f, 8.f));
	Box(Col(TEXT("7A4F2E")), FVector(-80.f, 385.f, 100.f), FVector(220.f, 30.f, 200.f), true);
	const TCHAR* const Books[] = { TEXT("A33B3B"), TEXT("3B5FA3"), TEXT("C9A227"), TEXT("3B8A5A"), TEXT("6B4A8C") };
	for (int32 Shelf = 0; Shelf < 3; ++Shelf)
	{
		for (int32 B = 0; B < 8; ++B)
		{
			Box(Col(Books[(B + Shelf) % 5]), FVector(-170.f + B * 24.f, 368.f, 40.f + Shelf * 60.f), FVector(16.f, 6.f, 40.f));
		}
	}
	Cyl(Col(TEXT("B5652F")), FVector(370.f, 320.f, 25.f), 50.f, 50.f, true);
	Ball(Col(TEXT("3F7D2E")), FVector(370.f, 320.f, 95.f), FVector(100.f, 100.f, 110.f));
	Painting(0, FVector(0.f, -397.f, 170.f), FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f));
	WallClock(FVector(447.f, -175.f, 200.f), FVector(-1.f, 0.f, 0.f));
	Cat(FVector(60.f, 150.f, 2.f), 200.f);
	Cyl(Col(TEXT("F5F5F0")), FVector(0.f, 30.f, 62.f), 16.f, 14.f);   // dzbanek z herbatą
	Cyl(Col(TEXT("F5F5F0")), FVector(0.f, 30.f, 71.f), 6.f, 4.f);
	Box(Col(TEXT("C9A227")), FVector(-25.f, -30.f, 56.f), FVector(22.f, 16.f, 3.f));    // talerzyk z ciastkami
	Ball(Col(TEXT("B07A45")), FVector(-30.f, -30.f, 59.f), FVector(6.f, 6.f, 2.f));
	Ball(Col(TEXT("B07A45")), FVector(-20.f, -28.f, 59.f), FVector(6.f, 6.f, 2.f));
	StartAmbient(TEXT("pokoj"));

	FMCSpot Spot;
	Spot.Location = FVector(-200.f, 0.f, StandZ);
	return Spot;
}

// ---------------------------------------------------------------------------
// Życie w scenie
// ---------------------------------------------------------------------------

void AMCScenery::FlyingBird(const FVector& Center, float Radius, float Height)
{
	FMCFlyer Bird;
	Bird.Body = Pivot(Center + FVector(Radius, 0.f, Height));
	const FLinearColor Dark = Col(TEXT("3A3A3A"));
	AddShape(SphereMesh, Dark, FVector::ZeroVector, FRotator::ZeroRotator, FVector(34.f, 14.f, 12.f), false, Bird.Body);
	AddShape(SphereMesh, Dark, FVector(18.f, 0.f, 4.f), FRotator::ZeroRotator, FVector(13.f, 12.f, 12.f), false, Bird.Body);
	AddShape(CubeMesh, Dark, FVector(-20.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(14.f, 10.f, 2.f), false, Bird.Body);
	Bird.WingL = Pivot(FVector(0.f, -6.f, 3.f), FRotator::ZeroRotator, Bird.Body);
	Bird.WingR = Pivot(FVector(0.f, 6.f, 3.f), FRotator::ZeroRotator, Bird.Body);
	AddShape(CubeMesh, Col(TEXT("4A4A4A")), FVector(0.f, -17.f, 0.f), FRotator::ZeroRotator, FVector(16.f, 34.f, 2.f), false, Bird.WingL);
	AddShape(CubeMesh, Col(TEXT("4A4A4A")), FVector(0.f, 17.f, 0.f), FRotator::ZeroRotator, FVector(16.f, 34.f, 2.f), false, Bird.WingR);
	Bird.Center = Center;
	Bird.Radius = Radius;
	Bird.Height = Height;
	Bird.Speed = Rng.FRandRange(0.1f, 0.2f) * (Rng.FRand() < 0.5f ? -1.f : 1.f);
	Bird.Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
	Bird.FlapHz = Rng.FRandRange(4.f, 7.f);
	Bird.FlapDeg = 35.f;
	Flyers.Add(Bird);
}

void AMCScenery::Butterfly(const FVector& Center)
{
	FMCFlyer Fly;
	Fly.bButterfly = true;
	Fly.Body = Pivot(Center + FVector(0.f, 0.f, 50.f));
	const TCHAR* const Colors[] = { TEXT("F4C430"), TEXT("F28C28"), TEXT("6CA6F5"), TEXT("F5F5F0") };
	const FLinearColor Wing = Col(Colors[Rng.RandRange(0, 3)]);
	AddShape(CubeMesh, Col(TEXT("2B2B2B")), FVector::ZeroVector, FRotator::ZeroRotator, FVector(6.f, 1.2f, 1.2f), false, Fly.Body);
	Fly.WingL = Pivot(FVector(0.f, -0.6f, 0.f), FRotator::ZeroRotator, Fly.Body);
	Fly.WingR = Pivot(FVector(0.f, 0.6f, 0.f), FRotator::ZeroRotator, Fly.Body);
	AddShape(CubeMesh, Wing, FVector(0.f, -3.5f, 0.f), FRotator::ZeroRotator, FVector(5.f, 7.f, 0.4f), false, Fly.WingL);
	AddShape(CubeMesh, Wing, FVector(0.f, 3.5f, 0.f), FRotator::ZeroRotator, FVector(5.f, 7.f, 0.4f), false, Fly.WingR);
	Fly.Center = Center;
	Fly.Radius = Rng.FRandRange(60.f, 140.f);
	Fly.Angle = Rng.FRandRange(0.f, 10.f);
	Fly.FlapHz = Rng.FRandRange(7.f, 10.f);
	Fly.FlapDeg = 60.f;
	Fly.Wander = FVector(Rng.FRandRange(0.4f, 0.8f), Rng.FRandRange(0.5f, 0.9f), Rng.FRandRange(0.9f, 1.6f));
	Flyers.Add(Fly);
}

void AMCScenery::Clouds(int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		FMCDrifter Cloud;
		Cloud.Comp = Pivot(FVector(Rng.FRandRange(-10000.f, 10000.f), Rng.FRandRange(-9000.f, 9000.f), Rng.FRandRange(3500.f, 5000.f)));
		const int32 Puffs = Rng.RandRange(3, 5);
		for (int32 J = 0; J < Puffs; ++J)
		{
			const FVector Offset(Rng.FRandRange(-700.f, 700.f), Rng.FRandRange(-350.f, 350.f), Rng.FRandRange(-80.f, 150.f));
			const FVector Size(Rng.FRandRange(900.f, 1700.f), Rng.FRandRange(700.f, 1100.f), Rng.FRandRange(300.f, 520.f));
			AddShape(SphereMesh, Col(TEXT("F7F9FC")), Offset, FRotator::ZeroRotator, Size, false, Cloud.Comp)->SetCastShadow(false);
		}
		Cloud.Speed = Rng.FRandRange(25.f, 55.f);
		Cloud.Wrap = 10000.f;
		Drifters.Add(Cloud);
	}
}

void AMCScenery::Grass(int32 Count, float Range)
{
	const TCHAR* const Greens[] = { TEXT("5F9E3A"), TEXT("6FAE45"), TEXT("4F8A30"), TEXT("7DBA52") };
	int32 Placed = 0;
	int32 Tries = 0;
	while (Placed < Count && Tries++ < Count * 6)
	{
		const FVector2D P(Rng.FRandRange(-Range * 0.4f, Range), Rng.FRandRange(-Range, Range));
		if (InClearArea(P))
		{
			continue;
		}
		const float H = Rng.FRandRange(25.f, 48.f);
		AddShape(ConeMesh, Col(Greens[Rng.RandRange(0, 3)]), FVector(P, H * 0.5f), FRotator(0.f, 0.f, Rng.FRandRange(-8.f, 8.f)),
			FVector(Rng.FRandRange(10.f, 18.f), Rng.FRandRange(10.f, 18.f), H), false)->SetCastShadow(false);
		++Placed;
	}
}

void AMCScenery::FountainDrops(const FVector& Top, int32 Count)
{
	const float Gravity = 600.f;
	const float Up = 260.f;
	const float Fall = Top.Z - 62.f; // do tafli w misie
	const float Period = (Up + FMath::Sqrt(Up * Up + 2.f * Gravity * Fall)) / Gravity;
	for (int32 I = 0; I < Count; ++I)
	{
		FMCDroplet Drop;
		const float Angle = I * 2.f * UE_PI / Count;
		Drop.Comp = AddShape(SphereMesh, Col(TEXT("BFE6FF")), Top, FRotator::ZeroRotator, FVector(6.f, 6.f, 8.f), false);
		Drop.Origin = Top;
		Drop.Horizontal = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 130.f;
		Drop.Up = Up;
		Drop.Period = Period;
		Drop.Phase = Period * I / Count;
		Droplets.Add(Drop);
	}
}

void AMCScenery::WaterSparkles(const FVector& Center, float Radius, int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		FMCDrifter Spark;
		Spark.Radius = Rng.FRandRange(Radius * 0.2f, Radius);
		Spark.Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
		Spark.AngularSpeed = Rng.FRandRange(0.01f, 0.03f);
		Spark.Center = Center;
		Spark.Comp = AddShape(SphereMesh, Col(Rng.FRand() < 0.5f ? TEXT("DDF1FF") : TEXT("9FD0F2")),
			Center, FRotator(0.f, Rng.FRandRange(0.f, 180.f), 0.f), FVector(Rng.FRandRange(40.f, 90.f), Rng.FRandRange(8.f, 14.f), 0.6f), false);
		Drifters.Add(Spark);
	}
}

void AMCScenery::WallClock(const FVector& Center, const FVector& Normal)
{
	// Zegar z prawdziwą godziną - pomaga w orientacji w czasie.
	const FRotator Face = FRotationMatrix::MakeFromXZ(Normal, FVector::UpVector).Rotator();
	AddShape(CylinderMesh, Col(TEXT("3A2A1F")), Center, Face + FRotator(90.f, 0.f, 0.f), FVector(52.f, 52.f, 4.f), false);
	AddShape(CylinderMesh, Col(TEXT("F8F5EC")), Center + Normal * 1.5f, Face + FRotator(90.f, 0.f, 0.f), FVector(46.f, 46.f, 4.f), false);
	USceneComponent* Dial = Pivot(Center + Normal * 4.f, Face);
	for (int32 Hour = 0; Hour < 12; ++Hour)
	{
		const float Rad = FMath::DegreesToRadians(Hour * 30.f);
		AddShape(CubeMesh, Col(TEXT("3A2A1F")), FVector(0.f, 19.f * FMath::Sin(Rad), 19.f * FMath::Cos(Rad)), FRotator::ZeroRotator,
			FVector(0.6f, Hour % 3 == 0 ? 2.4f : 1.4f, Hour % 3 == 0 ? 4.f : 2.5f), false, Dial);
	}
	ClockHour = Pivot(FVector(0.5f, 0.f, 0.f), FRotator::ZeroRotator, Dial);
	ClockMinute = Pivot(FVector(1.0f, 0.f, 0.f), FRotator::ZeroRotator, Dial);
	ClockSecond = Pivot(FVector(1.5f, 0.f, 0.f), FRotator::ZeroRotator, Dial);
	AddShape(CubeMesh, Col(TEXT("222222")), FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(0.6f, 2.4f, 13.f), false, ClockHour);
	AddShape(CubeMesh, Col(TEXT("222222")), FVector(0.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(0.6f, 1.6f, 18.f), false, ClockMinute);
	AddShape(CubeMesh, Col(TEXT("C0392B")), FVector(0.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(0.6f, 0.7f, 20.f), false, ClockSecond);
	AddShape(SphereMesh, Col(TEXT("222222")), FVector(2.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(2.5f, 2.5f, 2.5f), false, Dial);
}

void AMCScenery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	UpdateWalkers(DeltaSeconds);

	for (FMCFlyer& F : Flyers)
	{
		if (!F.Body)
		{
			continue;
		}
		FVector Pos;
		float Yaw;
		if (F.bDuck)
		{
			// Kaczka powoli pływa po okręgu i lekko kołysze się na wodzie.
			F.Angle += F.Speed * DeltaSeconds;
			Pos = F.Center + FVector(FMath::Cos(F.Angle) * F.Radius, FMath::Sin(F.Angle) * F.Radius, FMath::Sin(Time * 1.7f + F.Angle * 5.f) * 1.2f);
			Yaw = FMath::RadiansToDegrees(F.Angle) + (F.Speed > 0.f ? 90.f : -90.f);
			F.Body->SetRelativeLocationAndRotation(Pos, FRotator(0.f, Yaw, FMath::Sin(Time * 1.3f + F.Angle) * 3.f));
			if (F.WingL) { F.WingL->SetRelativeRotation(FRotator(-FMath::Max(0.f, FMath::Sin(Time * 0.8f + F.Angle * 3.f)) * 25.f, 0.f, 0.f)); }
			continue;
		}
		if (F.bButterfly)
		{
			// Motyl krąży nieregularnie nad kwiatami.
			const float T = Time + F.Angle;
			Pos = F.Center + FVector(FMath::Sin(T * F.Wander.X) * F.Radius, FMath::Sin(T * F.Wander.Y + 1.3f) * F.Radius, 45.f + FMath::Sin(T * F.Wander.Z) * 22.f);
			const FVector Vel(FMath::Cos(T * F.Wander.X) * F.Wander.X, FMath::Cos(T * F.Wander.Y + 1.3f) * F.Wander.Y, 0.f);
			Yaw = static_cast<float>(Vel.Rotation().Yaw);
		}
		else
		{
			F.Angle += F.Speed * DeltaSeconds;
			Pos = F.Center + FVector(FMath::Cos(F.Angle) * F.Radius, FMath::Sin(F.Angle) * F.Radius, F.Height + FMath::Sin(F.Angle * 3.f) * 80.f);
			Yaw = FMath::RadiansToDegrees(F.Angle) + (F.Speed > 0.f ? 90.f : -90.f);
		}
		F.Body->SetRelativeLocationAndRotation(Pos, FRotator(0.f, Yaw, 0.f));
		const float Flap = FMath::Sin(Time * F.FlapHz * 2.f * UE_PI) * F.FlapDeg;
		if (F.WingL) { F.WingL->SetRelativeRotation(FRotator(0.f, 0.f, -Flap)); }
		if (F.WingR) { F.WingR->SetRelativeRotation(FRotator(0.f, 0.f, Flap)); }
	}

	for (FMCBobber& B : Bobbers)
	{
		if (B.Comp)
		{
			const float W = Time * B.Hz * 2.f * UE_PI + B.Phase;
			B.Comp->SetRelativeLocationAndRotation(B.BaseLocation + FVector(0.f, 0.f, FMath::Sin(W) * B.Lift),
				B.BaseRotation + FRotator(FMath::Sin(W * 0.7f) * B.RollDeg * 0.5f, 0.f, FMath::Sin(W) * B.RollDeg));
		}
	}

	for (FMCDrifter& D : Drifters)
	{
		if (!D.Comp)
		{
			continue;
		}
		if (D.Speed > 0.f)
		{
			FVector Loc = D.Comp->GetRelativeLocation();
			Loc.X += D.Speed * DeltaSeconds;
			if (Loc.X > D.Wrap)
			{
				Loc.X -= 2.f * D.Wrap;
			}
			D.Comp->SetRelativeLocation(Loc);
		}
		else if (D.Radius > 0.f)
		{
			D.Angle += D.AngularSpeed * DeltaSeconds;
			D.Comp->SetRelativeLocation(D.Center + FVector(FMath::Cos(D.Angle) * D.Radius, FMath::Sin(D.Angle) * D.Radius, FMath::Sin(Time * 1.3f + D.Angle * 7.f) * 0.8f));
		}
	}

	const float Gravity = 600.f;
	for (FMCDroplet& Drop : Droplets)
	{
		if (Drop.Comp)
		{
			const float T = FMath::Fmod(Time + Drop.Phase, Drop.Period);
			Drop.Comp->SetRelativeLocation(Drop.Origin + Drop.Horizontal * T + FVector(0.f, 0.f, Drop.Up * T - 0.5f * Gravity * T * T));
		}
	}

	if (HeadPivot)
	{
		// Rozmówczyni lekko kiwa głową i rozgląda się, jakby słuchała.
		HeadPivot->SetRelativeRotation(HeadBaseRotation + FRotator(FMath::Sin(Time * 1.7f) * 4.f, FMath::Sin(Time * 0.6f) * 9.f, FMath::Sin(Time * 0.9f) * 2.f));
	}

	if (ClockSecond && ClockMinute && ClockHour)
	{
		const FDateTime Now = FDateTime::Now();
		const float Sec = static_cast<float>(Now.GetSecond());
		const float Min = static_cast<float>(Now.GetMinute()) + Sec / 60.f;
		const float Hr = static_cast<float>(Now.GetHour() % 12) + Min / 60.f;
		// Obrót wokół osi X tarczy (skierowanej do widza) - zgodnie z ruchem wskazówek zegara.
		ClockSecond->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Sec * 6.f)));
		ClockMinute->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Min * 6.f)));
		ClockHour->SetRelativeRotation(FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Hr * 30.f)));
	}
}

// ---------------------------------------------------------------------------
// Dźwięki natury generowane w kodzie (wiatr, ptaki, woda, zegar) - bez plików audio
// ---------------------------------------------------------------------------

namespace
{
	constexpr int32 AmbientRate = 22050;

	void GenerateAmbient(TArray<int16>& Out, const FString& Kind, FRandomStream& R)
	{
		const float Seconds = 40.f;
		const int32 N = static_cast<int32>(AmbientRate * Seconds);
		const int32 Fade = AmbientRate; // 1 s przenikania na styku pętli
		TArray<float> Buf;
		Buf.SetNumZeroed(N + Fade);

		float Wind = 0.f, Water = 0.f, Splash = 0.f, Room = 0.f, Tick = 0.f;
		int32 Chirps = 0;
		if (Kind == TEXT("las"))          { Wind = 0.07f; Chirps = 30; }
		else if (Kind == TEXT("ogrod"))   { Wind = 0.04f; Chirps = 20; }
		else if (Kind == TEXT("park"))    { Wind = 0.035f; Chirps = 16; Splash = 0.03f; }
		else if (Kind == TEXT("jezioro")) { Wind = 0.05f; Chirps = 8; Water = 0.12f; }
		else if (Kind == TEXT("pokoj"))   { Room = 0.02f; Tick = 0.05f; }
		else                              { Room = 0.025f; }

		float Brown = 0.f;
		float Low = 0.f;
		float High = 0.f;
		for (int32 I = 0; I < N + Fade; ++I)
		{
			const float T = static_cast<float>(I) / AmbientRate;
			const float White = R.FRandRange(-1.f, 1.f);
			Brown = Brown * 0.997f + White * 0.03f;
			Low += 0.04f * (White - Low);
			High += 0.3f * (White - High);
			float S = 0.f;
			if (Wind > 0.f)
			{
				const float Swell = (0.6f + 0.4f * FMath::Sin(2.f * UE_PI * T / 7.3f)) * (0.75f + 0.25f * FMath::Sin(2.f * UE_PI * T / 3.1f + 1.f));
				S += Brown * Wind * Swell * 2.f;
			}
			if (Water > 0.f)
			{
				const float Wave = 0.5f + 0.5f * FMath::Sin(2.f * UE_PI * T / 3.7f);
				S += Low * Water * Wave * Wave * 4.f;
			}
			if (Splash > 0.f)
			{
				S += (White - High) * Splash;
			}
			if (Room > 0.f)
			{
				S += Brown * Room;
			}
			if (Tick > 0.f)
			{
				const float InSecond = FMath::Fmod(T, 1.f);
				if (InSecond < 0.012f)
				{
					S += FMath::Sin(2.f * UE_PI * 1800.f * InSecond) * FMath::Exp(-InSecond * 400.f) * Tick;
				}
			}
			Buf[I] = S;
		}

		// Ptaki: krótkie serie świergotu o różnych wysokościach
		for (int32 C = 0; C < Chirps; ++C)
		{
			float Start = R.FRandRange(0.f, Seconds);
			const int32 Notes = R.RandRange(2, 6);
			const float Base = R.FRandRange(2300.f, 4500.f);
			const float Sweep = R.FRandRange(0.7f, 1.4f);
			const float Amp = R.FRandRange(0.05f, 0.11f);
			for (int32 Note = 0; Note < Notes; ++Note)
			{
				const float Dur = R.FRandRange(0.05f, 0.12f);
				const float F0 = Base * R.FRandRange(0.92f, 1.08f);
				const int32 S0 = static_cast<int32>(Start * AmbientRate);
				const int32 Len = static_cast<int32>(Dur * AmbientRate);
				float Phase = 0.f;
				for (int32 K = 0; K < Len && S0 + K < N + Fade; ++K)
				{
					const float X = static_cast<float>(K) / Len;
					const float Freq = F0 * FMath::Lerp(1.f, Sweep, X);
					Phase += 2.f * UE_PI * Freq / AmbientRate;
					const float Env = FMath::Pow(FMath::Sin(UE_PI * X), 1.5f);
					Buf[S0 + K] += FMath::Sin(Phase) * Env * Amp;
				}
				Start += Dur + R.FRandRange(0.03f, 0.09f);
			}
		}

		for (int32 I = 0; I < Fade; ++I)
		{
			const float A = static_cast<float>(I) / Fade;
			Buf[I] = Buf[I] * A + Buf[N + I] * (1.f - A);
		}

		Out.SetNumUninitialized(N);
		for (int32 I = 0; I < N; ++I)
		{
			Out[I] = static_cast<int16>(FMath::Clamp(Buf[I], -1.f, 1.f) * 30000.f);
		}
	}
}

void AMCScenery::StartAmbient(const FString& Kind)
{
	if (!FMCConfig::Get().Bool(TEXT("ustawienia.dzwieki_natury"), true))
	{
		return;
	}
	FRandomStream SoundRng(7 + Kind.Len());
	GenerateAmbient(AmbientPcm, Kind, SoundRng);
	AmbientCursor = 0;

	AmbientWave = NewObject<USoundWaveProcedural>(this);
	AmbientWave->SetSampleRate(AmbientRate);
	AmbientWave->NumChannels = 1;
	AmbientWave->Duration = INDEFINITELY_LOOPING_DURATION;
	AmbientWave->SoundGroup = SOUNDGROUP_Default;
	AmbientWave->bLooping = false;
	AmbientWave->OnSoundWaveProceduralUnderflow.BindUObject(this, &AMCScenery::OnAmbientUnderflow);
	OnAmbientUnderflow(AmbientWave, AmbientRate * 2);

	Ambient = NewObject<UAudioComponent>(this);
	Ambient->SetupAttachment(Root);
	Ambient->bAllowSpatialization = false;
	Ambient->bAutoActivate = false;
	Ambient->SetSound(AmbientWave);
	Ambient->SetVolumeMultiplier(static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.glosnosc_natury"), 0.7)));
	Ambient->RegisterComponent();
	Ambient->Play();
}

void AMCScenery::OnAmbientUnderflow(USoundWaveProcedural* Wave, int32 SamplesRequired)
{
	// Wołane z wątku audio: tylko dokładamy kolejne próbki z gotowej pętli.
	if (!Wave || AmbientPcm.Num() == 0)
	{
		return;
	}
	int32 Remaining = FMath::Max(SamplesRequired, AmbientRate / 4);
	while (Remaining > 0)
	{
		const int32 Chunk = FMath::Min(Remaining, AmbientPcm.Num() - AmbientCursor);
		Wave->QueueAudio(reinterpret_cast<const uint8*>(AmbientPcm.GetData() + AmbientCursor), Chunk * static_cast<int32>(sizeof(int16)));
		AmbientCursor = (AmbientCursor + Chunk) % AmbientPcm.Num();
		Remaining -= Chunk;
	}
}

void AMCScenery::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AmbientWave)
	{
		AmbientWave->OnSoundWaveProceduralUnderflow.Unbind();
	}
	if (Ambient)
	{
		Ambient->Stop();
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Dodatkowe modele
// ---------------------------------------------------------------------------

void AMCScenery::Duck(const FVector& Center, float Radius, bool bMale)
{
	FMCFlyer D;
	D.bDuck = true;
	D.Body = Pivot(Center + FVector(Radius, 0.f, 0.f));
	const FLinearColor Body = Col(bMale ? TEXT("8C8C86") : TEXT("8A6A48"));
	AddShape(SphereMesh, Body, FVector(0.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(42.f, 24.f, 18.f), false, D.Body);
	AddShape(SphereMesh, Col(bMale ? TEXT("5A4030") : TEXT("7A5A3A")), FVector(12.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(18.f, 18.f, 14.f), false, D.Body); // pierś
	AddShape(CubeMesh, Col(bMale ? TEXT("3A3A3A") : TEXT("6A4E30")), FVector(-21.f, 0.f, 11.f), FRotator(20.f, 0.f, 0.f), FVector(10.f, 10.f, 3.f), false, D.Body); // ogon
	// Głowa na osobnym punkcie, żeby mogła się zanurzać
	D.WingL = Pivot(FVector(14.f, 0.f, 14.f), FRotator::ZeroRotator, D.Body);
	AddShape(CylinderMesh, Col(bMale ? TEXT("1E6B3A") : TEXT("7A5A3A")), FVector(0.f, 0.f, 5.f), FRotator::ZeroRotator, FVector(7.f, 7.f, 12.f), false, D.WingL); // szyja
	AddShape(SphereMesh, Col(bMale ? TEXT("1E6B3A") : TEXT("7A5A3A")), FVector(3.f, 0.f, 13.f), FRotator::ZeroRotator, FVector(14.f, 11.f, 11.f), false, D.WingL);
	AddShape(CubeMesh, Col(TEXT("E8B830")), FVector(12.f, 0.f, 12.f), FRotator::ZeroRotator, FVector(8.f, 5.f, 2.5f), false, D.WingL);
	AddShape(SphereMesh, Col(TEXT("111111")), FVector(7.f, 4.5f, 15.f), FRotator::ZeroRotator, FVector(2.f, 1.5f, 2.f), false, D.WingL);
	AddShape(SphereMesh, Col(TEXT("111111")), FVector(7.f, -4.5f, 15.f), FRotator::ZeroRotator, FVector(2.f, 1.5f, 2.f), false, D.WingL);
	if (bMale)
	{
		AddShape(CylinderMesh, Col(TEXT("F2F2EE")), FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(8.f, 8.f, 1.5f), false, D.WingL); // biała obróżka
	}
	D.Center = Center;
	D.Radius = Radius;
	D.Speed = Rng.FRandRange(0.03f, 0.06f) * (Rng.FRand() < 0.5f ? -1.f : 1.f);
	D.Angle = Rng.FRandRange(0.f, 2.f * UE_PI);
	Flyers.Add(D);
}

void AMCScenery::Cat(const FVector& Base, float Yaw)
{
	// Zwinięty, śpiący kot - oddycha (lekko się unosi).
	USceneComponent* CatRoot = Pivot(Base, FRotator(0.f, Yaw, 0.f));
	const FLinearColor Fur = Col(TEXT("D9822B"));
	const FLinearColor Stripe = Col(TEXT("B5651D"));
	AddShape(SphereMesh, Fur, FVector(0.f, 0.f, 12.f), FRotator::ZeroRotator, FVector(46.f, 32.f, 22.f), false, CatRoot);
	AddShape(SphereMesh, Stripe, FVector(-4.f, 0.f, 20.f), FRotator::ZeroRotator, FVector(26.f, 28.f, 8.f), false, CatRoot);
	AddShape(SphereMesh, Fur, FVector(20.f, 10.f, 12.f), FRotator::ZeroRotator, FVector(18.f, 17.f, 15.f), false, CatRoot);
	AddShape(ConeMesh, Fur, FVector(24.f, 6.f, 21.f), FRotator(0.f, 0.f, -15.f), FVector(6.f, 6.f, 8.f), false, CatRoot);
	AddShape(ConeMesh, Fur, FVector(24.f, 15.f, 21.f), FRotator(0.f, 0.f, 15.f), FVector(6.f, 6.f, 8.f), false, CatRoot);
	AddShape(SphereMesh, Col(TEXT("F2C9A0")), FVector(28.f, 10.f, 10.f), FRotator::ZeroRotator, FVector(7.f, 8.f, 6.f), false, CatRoot);
	AddShape(CubeMesh, Col(TEXT("2B2B2B")), FVector(28.5f, 7.f, 14.f), FRotator::ZeroRotator, FVector(1.f, 3.f, 0.6f), false, CatRoot); // zamknięte oczy
	AddShape(CubeMesh, Col(TEXT("2B2B2B")), FVector(28.5f, 13.f, 14.f), FRotator::ZeroRotator, FVector(1.f, 3.f, 0.6f), false, CatRoot);
	AddShape(CylinderMesh, Fur, FVector(8.f, -16.f, 6.f), FRotator(0.f, 70.f, 90.f), FVector(7.f, 7.f, 40.f), false, CatRoot); // ogon
	FMCBobber Breath;
	Breath.Comp = CatRoot;
	Breath.BaseLocation = Base;
	Breath.BaseRotation = FRotator(0.f, Yaw, 0.f);
	Breath.Lift = 0.6f;
	Breath.RollDeg = 0.f;
	Breath.Hz = 0.35f;
	Bobbers.Add(Breath);
}

void AMCScenery::Hills(int32 Count, float Radius)
{
	// Wzgórza i las na horyzoncie (kolory lekko "zamglone" przez odległość).
	const TCHAR* const Far[] = { TEXT("5E7F5A"), TEXT("6B8A66"), TEXT("57775A"), TEXT("6F8F75") };
	for (int32 I = 0; I < Count; ++I)
	{
		const float Angle = I * 2.f * UE_PI / Count + Rng.FRandRange(-0.08f, 0.08f);
		const float Dist = Radius * Rng.FRandRange(0.9f, 1.15f);
		const FVector P(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, -200.f);
		AddShape(SphereMesh, Col(Far[Rng.RandRange(0, 3)]), P, FRotator(0.f, FMath::RadiansToDegrees(Angle), 0.f),
			FVector(Rng.FRandRange(2500.f, 4000.f), Rng.FRandRange(5000.f, 7500.f), Rng.FRandRange(1400.f, 3000.f)), false)->SetCastShadow(false);
	}
}

void AMCScenery::GroundPatches(int32 Count, float Range, const FLinearColor& Base)
{
	// Plamy jaśniejszej i ciemniejszej trawy, żeby ziemia nie była jednolita.
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector2D P(Rng.FRandRange(-Range, Range), Rng.FRandRange(-Range, Range));
		if (InClearArea(P))
		{
			continue;
		}
		const float Tint = Rng.FRandRange(0.85f, 1.15f);
		const FLinearColor Color(Base.R * Tint, Base.G * Rng.FRandRange(0.9f, 1.12f), Base.B * Tint, 1.f);
		AddShape(CylinderMesh, Color, FVector(P, 0.4f), FRotator::ZeroRotator, FVector(Rng.FRandRange(500.f, 1600.f), Rng.FRandRange(500.f, 1600.f), 0.8f), false)->SetCastShadow(false);
	}
}

void AMCScenery::RopeBarrier(const FVector& Center, const FVector& Along, float HalfWidth)
{
	const FLinearColor Brass = Col(TEXT("B8923A"));
	for (const float Side : { -1.f, 1.f })
	{
		const FVector Post = Center + Along * HalfWidth * Side;
		Cyl(Brass, Post + FVector(0.f, 0.f, 47.f), 6.f, 94.f, true);
		Cyl(Brass, Post + FVector(0.f, 0.f, 1.5f), 26.f, 3.f);
		Ball(Brass, Post + FVector(0.f, 0.f, 97.f), FVector(9.f, 9.f, 9.f));
	}
	const FRotator RopeRot = FRotationMatrix::MakeFromZ(Along).Rotator();
	AddShape(CylinderMesh, Col(TEXT("8B1E1E")), Center + FVector(0.f, 0.f, 86.f), RopeRot, FVector(3.f, 3.f, HalfWidth * 2.f), false);
}

UWidgetComponent* AMCScenery::WorldCard(const FVector& Center, const FVector& Normal, float WidthCm, float HeightCm, float LongPixels, bool bOpaque)
{
	UWidgetComponent* Card = NewObject<UWidgetComponent>(this);
	Card->SetupAttachment(Root);
	Card->SetWidgetSpace(EWidgetSpace::World);
	Card->SetWidgetClass(UMCWorldCardWidget::StaticClass());
	const float Aspect = WidthCm / FMath::Max(1.f, HeightCm);
	const FVector2D Draw = Aspect >= 1.f ? FVector2D(LongPixels, LongPixels / Aspect) : FVector2D(LongPixels * Aspect, LongPixels);
	Card->SetDrawSize(Draw);
	Card->SetPivot(FVector2D(0.5f, 0.5f));
	Card->SetBlendMode(bOpaque ? EWidgetBlendMode::Opaque : EWidgetBlendMode::Transparent);
	Card->SetTwoSided(false);
	Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Card->SetCastShadow(false);
	Card->SetRelativeLocationAndRotation(Center, Normal.Rotation());
	Card->SetRelativeScale3D(FVector(WidthCm / Draw.X));
	Card->RegisterComponent();
	Card->InitWidget();
	return Card;
}

// ---------------------------------------------------------------------------
// Chodzące postacie i zwierzęta
// ---------------------------------------------------------------------------

int32 AMCScenery::AddWalker(EMCWalkerKind Kind, const TArray<FVector>& Path, int32 StartIndex, float Speed)
{
	FMCWalker W;
	W.Kind = Kind;
	W.Path = Path;
	W.Speed = Speed;
	W.Seed = Rng.FRandRange(0.f, 100.f);
	W.PauseAt.Init(0.f, Path.Num());
	W.FaceYaw.Init(1000.f, Path.Num());
	const int32 Start = Path.Num() > 0 ? FMath::Clamp(StartIndex, 0, Path.Num() - 1) : 0;
	const FVector StartPos = Path.Num() > 0 ? Path[Start] : FVector::ZeroVector;
	W.Next = Path.Num() > 0 ? (Start + 1) % Path.Num() : 0;
	if (Path.Num() > 1)
	{
		W.Yaw = static_cast<float>((Path[W.Next] - StartPos).Rotation().Yaw);
	}
	W.Body = Pivot(FVector(StartPos.X, StartPos.Y, 0.f), FRotator(0.f, W.Yaw, 0.f));
	return Walkers.Add(W);
}

void AMCScenery::SetPauses(int32 Walker, float MinSeconds, float MaxSeconds)
{
	if (!Walkers.IsValidIndex(Walker))
	{
		return;
	}
	for (float& Pause : Walkers[Walker].PauseAt)
	{
		Pause = Rng.FRandRange(MinSeconds, MaxSeconds);
	}
}

int32 AMCScenery::Pedestrian(const TArray<FVector>& Path, int32 StartIndex, const FLinearColor& Coat, const FLinearColor& Trousers, const FLinearColor& Hair, bool bHat, float Speed)
{
	const int32 Index = AddWalker(EMCWalkerKind::Person, Path, StartIndex, Speed);
	FMCWalker& W = Walkers[Index];
	USceneComponent* Body = W.Body;
	const FLinearColor Skin = Col(TEXT("E8B98F"));
	const FLinearColor Shoe = Col(TEXT("2B2522"));

	for (const float Side : { -1.f, 1.f })
	{
		// Nogi: biodro na 92 cm, noga wisi w dół, but z przodu.
		USceneComponent* Hip = Pivot(FVector(0.f, Side * 11.f, 92.f), FRotator::ZeroRotator, Body);
		AddShape(CylinderMesh, Trousers, FVector(0.f, 0.f, -44.f), FRotator::ZeroRotator, FVector(15.f, 15.f, 88.f), false, Hip);
		AddShape(CubeMesh, Shoe, FVector(6.f, 0.f, -88.f), FRotator::ZeroRotator, FVector(27.f, 12.f, 8.f), false, Hip);
		W.Swings.Add({ Hip, Side * 24.f });

		// Ręce: bark na 146 cm, ręka kołysze się przeciwnie do nogi po tej samej stronie.
		USceneComponent* Shoulder = Pivot(FVector(0.f, Side * 25.f, 146.f), FRotator::ZeroRotator, Body);
		AddShape(CylinderMesh, Coat, FVector(0.f, 0.f, -30.f), FRotator::ZeroRotator, FVector(11.f, 11.f, 60.f), false, Shoulder);
		AddShape(SphereMesh, Skin, FVector(0.f, 0.f, -63.f), FRotator::ZeroRotator, FVector(10.f, 9.f, 11.f), false, Shoulder);
		W.Swings.Add({ Shoulder, -Side * 17.f });
	}

	// Tułów w płaszczu (dół płaszcza szerszy), szalik.
	AddShape(CylinderMesh, Coat, FVector(0.f, 0.f, 122.f), FRotator::ZeroRotator, FVector(27.f, 42.f, 60.f), false, Body);
	AddShape(CylinderMesh, Coat, FVector(0.f, 0.f, 92.f), FRotator::ZeroRotator, FVector(31.f, 44.f, 22.f), false, Body);
	AddShape(CylinderMesh, Col(TEXT("B91C1C")), FVector(0.f, 0.f, 151.f), FRotator::ZeroRotator, FVector(22.f, 24.f, 7.f), false, Body);

	// Głowa (osobny punkt obrotu - rozgląda się na postojach).
	W.Head = Pivot(FVector(0.f, 0.f, 153.f), FRotator::ZeroRotator, Body);
	AddShape(SphereMesh, Skin, FVector(1.f, 0.f, 14.f), FRotator::ZeroRotator, FVector(21.f, 19.f, 25.f), false, W.Head);
	AddShape(SphereMesh, Hair, FVector(-3.f, 0.f, 19.f), FRotator::ZeroRotator, FVector(22.f, 21.f, 19.f), false, W.Head);
	AddShape(SphereMesh, Skin, FVector(11.f, 0.f, 12.f), FRotator::ZeroRotator, FVector(5.f, 5.f, 6.f), false, W.Head);
	for (const float Side : { -1.f, 1.f })
	{
		AddShape(SphereMesh, Col(TEXT("1F2937")), FVector(10.f, Side * 4.f, 16.f), FRotator::ZeroRotator, FVector(2.5f, 2.5f, 2.5f), false, W.Head);
	}
	if (bHat)
	{
		AddShape(CylinderMesh, Trousers, FVector(0.f, 0.f, 26.f), FRotator::ZeroRotator, FVector(36.f, 36.f, 2.f), false, W.Head);
		AddShape(CylinderMesh, Trousers, FVector(0.f, 0.f, 30.f), FRotator::ZeroRotator, FVector(23.f, 23.f, 10.f), false, W.Head);
	}
	return Index;
}

int32 AMCScenery::Dog(int32 Leader, const FLinearColor& Fur)
{
	if (!Walkers.IsValidIndex(Leader))
	{
		return INDEX_NONE;
	}
	const FVector Start = Walkers[Leader].Body->GetRelativeLocation() + FVector(-40.f, 60.f, 0.f);
	const int32 Index = AddWalker(EMCWalkerKind::Dog, { Start }, 0, Walkers[Leader].Speed * 1.4f);
	FMCWalker& W = Walkers[Index];
	W.Leader = Leader;
	W.Stride = 70.f;
	W.PersonalSpace = 120.f;
	USceneComponent* Body = W.Body;
	const FLinearColor Dark = Col(TEXT("3B2A1A"));

	AddShape(CylinderMesh, Fur, FVector(0.f, 0.f, 42.f), FRotator(90.f, 0.f, 0.f), FVector(24.f, 22.f, 58.f), false, Body);
	for (const float FrontBack : { -1.f, 1.f })
	{
		for (const float Side : { -1.f, 1.f })
		{
			USceneComponent* Leg = Pivot(FVector(FrontBack * 21.f, Side * 8.f, 36.f), FRotator::ZeroRotator, Body);
			AddShape(CylinderMesh, Fur, FVector(0.f, 0.f, -17.f), FRotator::ZeroRotator, FVector(7.f, 7.f, 34.f), false, Leg);
			AddShape(SphereMesh, Dark, FVector(2.f, 0.f, -34.f), FRotator::ZeroRotator, FVector(9.f, 7.f, 5.f), false, Leg);
			W.Swings.Add({ Leg, FrontBack * Side * 30.f }); // przekątne nogi razem (kłus)
		}
	}
	W.Head = Pivot(FVector(30.f, 0.f, 52.f), FRotator::ZeroRotator, Body);
	AddShape(SphereMesh, Fur, FVector(6.f, 0.f, 6.f), FRotator::ZeroRotator, FVector(20.f, 17.f, 18.f), false, W.Head);
	AddShape(SphereMesh, Fur, FVector(18.f, 0.f, 2.f), FRotator::ZeroRotator, FVector(14.f, 10.f, 9.f), false, W.Head);
	AddShape(SphereMesh, Col(TEXT("111111")), FVector(25.f, 0.f, 4.f), FRotator::ZeroRotator, FVector(4.f, 4.f, 4.f), false, W.Head);
	AddShape(SphereMesh, Col(TEXT("D14D5B")), FVector(20.f, 0.f, -3.f), FRotator(20.f, 0.f, 0.f), FVector(5.f, 4.f, 2.f), false, W.Head); // język
	for (const float Side : { -1.f, 1.f })
	{
		AddShape(SphereMesh, Dark, FVector(4.f, Side * 8.f, 10.f), FRotator(0.f, 0.f, Side * 20.f), FVector(6.f, 3.f, 13.f), false, W.Head);
		AddShape(SphereMesh, Col(TEXT("111111")), FVector(13.f, Side * 4.f, 9.f), FRotator::ZeroRotator, FVector(3.f, 3.f, 3.f), false, W.Head);
	}
	W.Tail = Pivot(FVector(-29.f, 0.f, 48.f), FRotator::ZeroRotator, Body);
	AddShape(CylinderMesh, Fur, FVector(-5.f, 0.f, 9.f), FRotator(-30.f, 0.f, 0.f), FVector(5.f, 5.f, 22.f), false, W.Tail);
	return Index;
}

int32 AMCScenery::Deer(const TArray<FVector>& Path, int32 StartIndex, bool bStag)
{
	const int32 Index = AddWalker(EMCWalkerKind::Deer, Path, StartIndex, 55.f);
	FMCWalker& W = Walkers[Index];
	W.Stride = 160.f;
	W.PersonalSpace = 600.f; // sarny są płochliwe - stoją, gdy ktoś jest blisko
	USceneComponent* Body = W.Body;
	const FLinearColor Fur = Col(TEXT("9A6634"));
	const FLinearColor Light = Col(TEXT("E9DCC8"));
	const FLinearColor Dark = Col(TEXT("2B1D12"));

	AddShape(CylinderMesh, Fur, FVector(0.f, 0.f, 105.f), FRotator(90.f, 0.f, 0.f), FVector(40.f, 34.f, 100.f), false, Body);
	AddShape(SphereMesh, Light, FVector(-50.f, 0.f, 112.f), FRotator::ZeroRotator, FVector(14.f, 20.f, 22.f), false, Body); // biały "lusterko"
	for (const float FrontBack : { -1.f, 1.f })
	{
		for (const float Side : { -1.f, 1.f })
		{
			USceneComponent* Leg = Pivot(FVector(FrontBack * 38.f, Side * 11.f, 96.f), FRotator::ZeroRotator, Body);
			AddShape(CylinderMesh, Fur, FVector(0.f, 0.f, -46.f), FRotator::ZeroRotator, FVector(8.f, 8.f, 92.f), false, Leg);
			AddShape(CylinderMesh, Dark, FVector(0.f, 0.f, -93.f), FRotator::ZeroRotator, FVector(7.f, 7.f, 6.f), false, Leg);
			W.Swings.Add({ Leg, FrontBack * Side * 22.f });
		}
	}
	// Szyja z głową na jednym punkcie obrotu - opuszcza się przy skubaniu trawy.
	W.Head = Pivot(FVector(44.f, 0.f, 120.f), FRotator::ZeroRotator, Body);
	AddShape(CylinderMesh, Fur, FVector(8.f, 0.f, 25.f), FRotator(-25.f, 0.f, 0.f), FVector(17.f, 15.f, 58.f), false, W.Head);
	AddShape(SphereMesh, Fur, FVector(24.f, 0.f, 54.f), FRotator(-20.f, 0.f, 0.f), FVector(32.f, 16.f, 17.f), false, W.Head);
	AddShape(SphereMesh, Dark, FVector(40.f, 0.f, 50.f), FRotator::ZeroRotator, FVector(6.f, 6.f, 5.f), false, W.Head);
	for (const float Side : { -1.f, 1.f })
	{
		AddShape(SphereMesh, Fur, FVector(14.f, Side * 9.f, 66.f), FRotator(0.f, 0.f, Side * 30.f), FVector(6.f, 3.f, 15.f), false, W.Head);
		AddShape(SphereMesh, Dark, FVector(28.f, Side * 7.f, 58.f), FRotator::ZeroRotator, FVector(3.f, 3.f, 3.f), false, W.Head);
		if (bStag)
		{
			AddShape(CylinderMesh, Col(TEXT("D6C3A0")), FVector(16.f, Side * 6.f, 76.f), FRotator(0.f, 0.f, Side * 15.f), FVector(3.f, 3.f, 22.f), false, W.Head);
			AddShape(CylinderMesh, Col(TEXT("D6C3A0")), FVector(20.f, Side * 8.f, 82.f), FRotator(-45.f, 0.f, 0.f), FVector(2.5f, 2.5f, 10.f), false, W.Head);
		}
	}
	return Index;
}

int32 AMCScenery::Squirrel(const FVector& Center, float Range)
{
	TArray<FVector> Path;
	for (int32 I = 0; I < 6; ++I)
	{
		Path.Add(Center + FVector(Rng.FRandRange(-Range, Range), Rng.FRandRange(-Range, Range), 0.f));
	}
	const int32 Index = AddWalker(EMCWalkerKind::Squirrel, Path, 0, 140.f);
	FMCWalker& W = Walkers[Index];
	W.Stride = 55.f;
	W.PersonalSpace = 250.f;
	SetPauses(Index, 1.f, 4.f);
	USceneComponent* Body = W.Body;
	const FLinearColor Fur = Col(TEXT("B4531F"));
	AddShape(SphereMesh, Fur, FVector(0.f, 0.f, 10.f), FRotator(-20.f, 0.f, 0.f), FVector(22.f, 12.f, 16.f), false, Body);
	AddShape(SphereMesh, Col(TEXT("F1E2C9")), FVector(5.f, 0.f, 9.f), FRotator::ZeroRotator, FVector(10.f, 9.f, 11.f), false, Body);
	W.Head = Pivot(FVector(10.f, 0.f, 17.f), FRotator::ZeroRotator, Body);
	AddShape(SphereMesh, Fur, FVector(3.f, 0.f, 2.f), FRotator::ZeroRotator, FVector(12.f, 10.f, 11.f), false, W.Head);
	AddShape(SphereMesh, Col(TEXT("111111")), FVector(8.f, 0.f, 2.f), FRotator::ZeroRotator, FVector(2.f, 2.f, 2.f), false, W.Head);
	for (const float Side : { -1.f, 1.f })
	{
		AddShape(ConeMesh, Fur, FVector(1.f, Side * 4.f, 10.f), FRotator::ZeroRotator, FVector(3.f, 3.f, 6.f), false, W.Head);
		AddShape(SphereMesh, Col(TEXT("111111")), FVector(6.f, Side * 3.5f, 4.f), FRotator::ZeroRotator, FVector(2.f, 2.f, 2.f), false, W.Head);
	}
	W.Tail = Pivot(FVector(-10.f, 0.f, 8.f), FRotator::ZeroRotator, Body);
	AddShape(SphereMesh, Fur, FVector(-6.f, 0.f, 16.f), FRotator(-15.f, 0.f, 0.f), FVector(12.f, 10.f, 32.f), false, W.Tail);
	return Index;
}

void AMCScenery::UpdateWalkers(float DeltaSeconds)
{
	if (Walkers.Num() == 0)
	{
		return;
	}
	FVector PlayerLocal(1.0e9, 1.0e9, 0.0);
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		PlayerLocal = GetActorTransform().InverseTransformPosition(Player->GetActorLocation());
	}

	for (FMCWalker& W : Walkers)
	{
		if (!W.Body)
		{
			continue;
		}
		FVector Pos = W.Body->GetRelativeLocation();
		Pos.Z = 0.f;

		// Cel: kolejny punkt trasy albo miejsce obok właściciela (pies).
		FVector Target = Pos;
		bool bHasTarget = false;
		if (W.Leader != INDEX_NONE && Walkers.IsValidIndex(W.Leader) && Walkers[W.Leader].Body)
		{
			const FMCWalker& L = Walkers[W.Leader];
			const FRotator LeaderRot(0.f, L.Yaw, 0.f);
			Target = L.Body->GetRelativeLocation() + LeaderRot.RotateVector(FVector(-20.f, 65.f, 0.f));
			Target.Z = 0.f;
			bHasTarget = FVector::Dist2D(Target, Pos) > 35.f;
		}
		else if (W.Path.Num() > 0)
		{
			if (W.PauseLeft > 0.f)
			{
				W.PauseLeft -= DeltaSeconds;
			}
			else
			{
				Target = W.Path[W.Next];
				if (FVector::Dist2D(Target, Pos) < 25.f)
				{
					W.PauseLeft = W.PauseAt.IsValidIndex(W.Next) ? W.PauseAt[W.Next] : 0.f;
					W.Next = (W.Next + 1) % W.Path.Num();
				}
				else
				{
					bHasTarget = true;
				}
			}
		}

		// Nikt nie wchodzi na użytkownika: zatrzymuje się, gdy stoi on na drodze.
		// Sarny i wiewiórki zastygają, gdy ktoś podejdzie blisko z dowolnej strony.
		const FVector Forward = FRotator(0.f, W.Yaw, 0.f).Vector();
		FVector ToPlayer = PlayerLocal - Pos;
		ToPlayer.Z = 0.f;
		const float Ahead = static_cast<float>(FVector::DotProduct(ToPlayer, Forward));
		const float Lateral = static_cast<float>((ToPlayer - Forward * Ahead).Size());
		const bool bShy = W.Kind == EMCWalkerKind::Deer || W.Kind == EMCWalkerKind::Squirrel;
		const bool bBlocked = bShy
			? ToPlayer.Size() < W.PersonalSpace
			: (Ahead > 0.f && Ahead < W.PersonalSpace && Lateral < 60.f);
		W.BlockedTime = bBlocked && bHasTarget ? W.BlockedTime + DeltaSeconds : 0.f;
		if (W.BlockedTime > 4.f && W.Leader == INDEX_NONE && W.Path.Num() > 1 && !bShy)
		{
			// Ktoś stoi na ścieżce dłużej: zawracamy do poprzedniego punktu.
			W.Next = (W.Next + W.Path.Num() - 1) % W.Path.Num();
			W.BlockedTime = 0.f;
		}

		float DesiredYaw = W.Yaw;
		float Step = 0.f;
		if (bHasTarget)
		{
			FVector To = Target - Pos;
			To.Z = 0.f;
			const float Dist = static_cast<float>(To.Size());
			DesiredYaw = static_cast<float>(To.Rotation().Yaw);
			const float Facing = FMath::Cos(FMath::DegreesToRadians(static_cast<float>(FRotator::NormalizeAxis(DesiredYaw - W.Yaw))));
			const float Speed = W.Leader != INDEX_NONE ? W.Speed * FMath::Clamp(Dist / 120.f, 0.5f, 1.4f) : W.Speed;
			if (!bBlocked && Facing > 0.f)
			{
				Step = FMath::Min(Dist, Speed * DeltaSeconds * FMath::Max(0.25f, Facing));
				Pos += To / Dist * Step;
			}
		}
		else if (W.PauseLeft > 0.f && W.FaceYaw.IsValidIndex((W.Next + W.Path.Num() - 1) % FMath::Max(1, W.Path.Num())))
		{
			const float Face = W.FaceYaw[(W.Next + W.Path.Num() - 1) % W.Path.Num()];
			if (Face < 999.f)
			{
				DesiredYaw = Face; // zwiedzający odwraca się przodem do obrazu
			}
		}
		W.Yaw += FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(DesiredYaw - W.Yaw)), -110.f * DeltaSeconds, 110.f * DeltaSeconds);

		const bool bMoving = Step > 0.f;
		W.SwingWeight = FMath::FInterpTo(W.SwingWeight, bMoving ? 1.f : 0.f, DeltaSeconds, 6.f);
		if (bMoving)
		{
			W.Phase += Step / W.Stride * 2.f * UE_PI;
		}
		const float Swing = FMath::Sin(W.Phase) * W.SwingWeight;
		for (const FMCSwing& S : W.Swings)
		{
			if (S.Comp)
			{
				S.Comp->SetRelativeRotation(FRotator(Swing * S.Amplitude, 0.f, 0.f));
			}
		}

		float Lift = 0.f;
		const float T = Time + W.Seed;
		switch (W.Kind)
		{
		case EMCWalkerKind::Person:
			Lift = FMath::Abs(Swing) * 2.f;
			if (W.Head)
			{
				// Na postoju lekko rozgląda się na boki.
				const float Look = (1.f - W.SwingWeight) * FMath::Sin(T * 0.6f) * 25.f;
				W.Head->SetRelativeRotation(FRotator(FMath::Sin(T * 0.9f) * 3.f, Look, 0.f));
			}
			break;
		case EMCWalkerKind::Dog:
			Lift = FMath::Abs(Swing) * 2.f;
			if (W.Tail) { W.Tail->SetRelativeRotation(FRotator(0.f, 0.f, FMath::Sin(T * (bMoving ? 10.f : 6.f)) * 28.f)); }
			if (W.Head) { W.Head->SetRelativeRotation(FRotator(0.f, (1.f - W.SwingWeight) * FMath::Sin(T * 0.8f) * 30.f, 0.f)); }
			break;
		case EMCWalkerKind::Deer:
			// Na postoju opuszcza głowę i skubie trawę, co jakiś czas ją unosi i nasłuchuje.
			W.Graze = FMath::FInterpTo(W.Graze, (!bMoving && !bBlocked && FMath::Sin(T * 0.35f) > -0.3f) ? 1.f : 0.f, DeltaSeconds, 1.5f);
			if (W.Head) { W.Head->SetRelativeRotation(FRotator(-W.Graze * 105.f + FMath::Sin(T * 3.f) * W.Graze * 3.f, (1.f - W.Graze) * (1.f - W.SwingWeight) * FMath::Sin(T * 0.5f) * 20.f, 0.f)); }
			break;
		case EMCWalkerKind::Squirrel:
			Lift = FMath::Abs(FMath::Sin(W.Phase)) * 14.f * W.SwingWeight; // skacze
			if (W.Tail) { W.Tail->SetRelativeRotation(FRotator(FMath::Sin(T * 5.f) * 10.f, 0.f, 0.f)); }
			if (W.Head) { W.Head->SetRelativeRotation(FRotator(0.f, (1.f - W.SwingWeight) * FMath::Sin(T * 2.3f) * 35.f, 0.f)); }
			break;
		}

		W.Body->SetRelativeLocationAndRotation(FVector(Pos.X, Pos.Y, Lift), FRotator(0.f, W.Yaw, 0.f));
	}
}

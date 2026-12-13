#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MCScenery.generated.h"

class UAudioComponent;
class UMaterialInstanceDynamic;
class USoundWaveProcedural;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class UWidgetComponent;

/** Miejsce, w którym ma stanąć użytkownik (środek kapsuły postaci i kierunek patrzenia). */
struct FMCSpot
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
};

// Animowane elementy sceny (zwykłe struktury; komponenty należą do aktora).
struct FMCFlyer
{
	USceneComponent* Body = nullptr;
	USceneComponent* WingL = nullptr;
	USceneComponent* WingR = nullptr;
	FVector Center = FVector::ZeroVector;
	float Radius = 1000.f;
	float Height = 1500.f;
	float Speed = 0.15f;
	float Angle = 0.f;
	float FlapHz = 6.f;
	float FlapDeg = 35.f;
	bool bButterfly = false;
	bool bDuck = false;
	FVector Wander = FVector(0.7f, 0.9f, 1.3f);
};

struct FMCBobber
{
	USceneComponent* Comp = nullptr;
	FVector BaseLocation = FVector::ZeroVector;
	FRotator BaseRotation = FRotator::ZeroRotator;
	float Lift = 2.f;
	float RollDeg = 2.f;
	float Hz = 0.25f;
	float Phase = 0.f;
};

struct FMCDrifter
{
	USceneComponent* Comp = nullptr;
	FVector Center = FVector::ZeroVector;
	float Radius = 0.f;      // > 0: krąży wokół środka (błyski na wodzie)
	float AngularSpeed = 0.f;
	float Angle = 0.f;
	float Speed = 0.f;       // > 0: dryfuje wzdłuż X i zawija (chmury)
	float Wrap = 10000.f;
};

struct FMCDroplet
{
	USceneComponent* Comp = nullptr;
	FVector Origin = FVector::ZeroVector;
	FVector Horizontal = FVector::ZeroVector;
	float Up = 250.f;
	float Period = 1.2f;
	float Phase = 0.f;
};

/** Chodzące postacie i zwierzęta (spacerowicze, pies, sarny, wiewiórki, zwiedzający). */
enum class EMCWalkerKind : uint8
{
	Person,
	Dog,
	Deer,
	Squirrel
};

struct FMCSwing
{
	USceneComponent* Comp = nullptr;
	float Amplitude = 0.f; // stopnie; znak = faza (lewa noga / prawa ręka razem)
};

struct FMCWalker
{
	EMCWalkerKind Kind = EMCWalkerKind::Person;
	USceneComponent* Body = nullptr;
	USceneComponent* Head = nullptr;
	USceneComponent* Tail = nullptr;
	TArray<FMCSwing> Swings;
	TArray<FVector> Path;       // punkty trasy (pętla)
	TArray<float> PauseAt;      // postój w punkcie [s]
	TArray<float> FaceYaw;      // zwrot podczas postoju (>= 1000 = bez zmiany)
	int32 Next = 0;
	int32 Leader = INDEX_NONE;  // pies idzie obok właściciela
	float Speed = 80.f;         // cm/s
	float Stride = 130.f;       // cm na pełny krok
	float Phase = 0.f;
	float SwingWeight = 0.f;
	float PauseLeft = 0.f;
	float BlockedTime = 0.f;
	float Yaw = 0.f;
	float Graze = 0.f;
	float PersonalSpace = 200.f;
	float Seed = 0.f;
};

/**
 * Proste sceny testowe budowane w locie z kształtów silnika (sześcian, walec,
 * stożek, kula) - bez żadnych assetów. Służą do testów interfejsu,
 * dopóki nie ma prawdziwego lasu kolegi.
 *
 * Sceny: start (ogród przy menu), las, park, jezioro, muzeum, poczekalnia.
 */
UCLASS()
class MECHACAREUI_API AMCScenery : public AActor
{
	GENERATED_BODY()

public:
	AMCScenery();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Buduje scenę i zwraca miejsce startu użytkownika. Nieznany identyfikator = las. */
	FMCSpot Build(FName SceneId);

	FName GetSceneId() const { return SceneId; }

	/** Muzeum: miejsce przed obrazem (bClose = przybliżenie). */
	FMCSpot GetPaintingSpot(int32 Index, bool bClose) const;
	int32 GetPaintingCount() const { return PaintingSpots.Num(); }

	/** Najbliższy punkt ścieżki; zwrot wzdłuż ścieżki, bliżej obecnego kierunku. */
	bool FindPathSpot(const FVector& From, float CurrentYaw, FMCSpot& OutSpot) const;

	/** Najbliższa ławka (miejsce przed siedziskiem, zwrot = kierunek siedzenia). */
	bool FindBench(const FVector& From, float MaxDistance, FMCSpot& OutSpot) const;

private:
	// Klocki
	UStaticMeshComponent* AddShape(UStaticMesh* Mesh, const FLinearColor& Color, const FVector& Location, const FRotator& Rotation, const FVector& SizeCm, bool bCollide, USceneComponent* Parent = nullptr);
	USceneComponent* Pivot(const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator, USceneComponent* Parent = nullptr);
	UStaticMeshComponent* Box(const FLinearColor& Color, const FVector& Center, const FVector& SizeCm, bool bCollide = false, float Yaw = 0.f);
	UStaticMeshComponent* Cyl(const FLinearColor& Color, const FVector& Center, float Diameter, float Height, bool bCollide = false, const FRotator& Rotation = FRotator::ZeroRotator);
	UStaticMeshComponent* Ball(const FLinearColor& Color, const FVector& Center, const FVector& SizeCm, bool bCollide = false);
	UStaticMeshComponent* ConeShape(const FLinearColor& Color, const FVector& Center, float Diameter, float Height);
	void Light(const FVector& Location, float Lumens, float Radius, const FLinearColor& Color);
	UMaterialInterface* MaterialFor(const FLinearColor& Color);

	// Elementy
	void Ground(const FLinearColor& Color, float Size);
	void Pine(const FVector& Base, float Scale);
	void Birch(const FVector& Base, float Scale);
	void LeafTree(const FVector& Base, float Scale);
	void Bush(const FVector& Base, float Scale);
	void Rock(const FVector& Base, float Scale);
	void Flowers(const FVector& Center, int32 Count, float Radius);
	void Bench(const FVector& Base, float Yaw);
	void Lamp(const FVector& Base);
	void BirdBranch(const FVector& Base);
	void Person(const FVector& SeatBase, float Yaw, const FLinearColor& Dress);
	void Armchair(const FVector& Base, float Yaw, const FLinearColor& Color);
	void Room(const FVector& Min, const FVector& Max, const FLinearColor& FloorColor, const FLinearColor& WallColor);
	void Painting(int32 Index, const FVector& Center, const FVector& Right, const FVector& Normal);
	void PaintRect(const FVector& Center, const FVector& Right, const FVector& Normal, float U0, float V0, float U1, float V1, int32 Layer, const FLinearColor& Color);
	void PaintOval(const FVector& Center, const FVector& Right, const FVector& Normal, float U, float V, float W, float H, int32 Layer, const FLinearColor& Color);
	bool InClearArea(const FVector2D& P) const;

	// Życie w scenie
	void FlyingBird(const FVector& Center, float Radius, float Height);
	void Duck(const FVector& Center, float Radius, bool bMale);
	void Cat(const FVector& Base, float Yaw);
	int32 AddWalker(EMCWalkerKind Kind, const TArray<FVector>& Path, int32 StartIndex, float Speed);
	int32 Pedestrian(const TArray<FVector>& Path, int32 StartIndex, const FLinearColor& Coat, const FLinearColor& Trousers, const FLinearColor& Hair, bool bHat, float Speed);
	int32 Dog(int32 Leader, const FLinearColor& Fur);
	int32 Deer(const TArray<FVector>& Path, int32 StartIndex, bool bStag);
	int32 Squirrel(const FVector& Center, float Range);
	void SetPauses(int32 Walker, float MinSeconds, float MaxSeconds);
	void UpdateWalkers(float DeltaSeconds);
	void Hills(int32 Count, float Radius);
	void GroundPatches(int32 Count, float Range, const FLinearColor& Base);
	void RopeBarrier(const FVector& Center, const FVector& Along, float HalfWidth);
	UWidgetComponent* WorldCard(const FVector& Center, const FVector& Normal, float WidthCm, float HeightCm, float LongPixels, bool bOpaque);
	void Butterfly(const FVector& Center);
	void Clouds(int32 Count);
	void Grass(int32 Count, float Range);
	void FountainDrops(const FVector& Top, int32 Count);
	void WaterSparkles(const FVector& Center, float Radius, int32 Count);
	void WallClock(const FVector& Center, const FVector& Normal);
	void StartAmbient(const FString& Kind);
	void OnAmbientUnderflow(USoundWaveProcedural* Wave, int32 SamplesRequired);

	// Sceny
	FMCSpot BuildGarden();
	FMCSpot BuildForest();
	FMCSpot BuildPark();
	FMCSpot BuildLake();
	FMCSpot BuildMuseum();
	FMCSpot BuildLounge();

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Materials;

	UPROPERTY() TObjectPtr<UAudioComponent> Ambient;
	UPROPERTY() TObjectPtr<USoundWaveProcedural> AmbientWave;
	TArray<int16> AmbientPcm;
	int32 AmbientCursor = 0;

	TArray<FMCFlyer> Flyers;
	TArray<FMCBobber> Bobbers;
	TArray<FMCDrifter> Drifters;
	TArray<FMCDroplet> Droplets;
	TArray<FMCWalker> Walkers;
	USceneComponent* HeadPivot = nullptr;
	FRotator HeadBaseRotation = FRotator::ZeroRotator;
	USceneComponent* ClockHour = nullptr;
	USceneComponent* ClockMinute = nullptr;
	USceneComponent* ClockSecond = nullptr;
	float Time = 0.f;

	FName SceneId = NAME_None;
	FRandomStream Rng;
	TArray<FBox2D> ClearAreas;
	TArray<FMCSpot> PaintingSpots;
	TArray<FMCSpot> PaintingCloseSpots;
	TArray<FMCSpot> BenchSpots;
	TArray<TPair<FVector, FVector>> PathSegments;
	void AddPath(const FVector& A, const FVector& B) { PathSegments.Add(TPair<FVector, FVector>(A, B)); }
};

#include "PBDCat.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "PBDGameState.h"
#include "PBDWorld.h"

APBDCat::APBDCat()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0, 840, 0);
	Move->AirControl = 0.8f;
	Move->MaxAcceleration = 3000;
	Move->BrakingDecelerationWalking = 2600;
	Move->GroundFriction = 10;
	Move->PerchRadiusThreshold = 4;
	Move->SetWalkableFloorAngle(50);
	// a cat nobody has joined as yet still stands on the ground (and can be stood on)
	Move->bRunPhysicsWithNoController = true;

	// cats can stand on each other: the capsule itself and a flat plate along the back
	GetCapsuleComponent()->CanCharacterStepUpOn = ECB_Yes;
	// the other cat's camera stops short of this cat instead of passing through its body
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	Back = CreateDefaultSubobject<UBoxComponent>(TEXT("Back"));
	Back->SetupAttachment(GetCapsuleComponent());
	Back->CanCharacterStepUpOn = ECB_Yes;
	Back->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Back->SetCollisionObjectType(ECC_Pawn);
	Back->SetCollisionResponseToAllChannels(ECR_Ignore);
	Back->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Back->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);

	Model = CreateDefaultSubobject<USceneComponent>(TEXT("Model"));
	Model->SetupAttachment(GetCapsuleComponent());

	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(GetCapsuleComponent());
	Arm->SetUsingAbsoluteRotation(true);
	Arm->bDoCollisionTest = true;
	Arm->ProbeSize = 10;
	Arm->bEnableCameraLag = true;
	Arm->CameraLagSpeed = 12;
	Arm->SocketOffset = FVector(0, 0, 30);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Arm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(70);
}

void APBDCat::Setup(int32 InId, const FPBDLevel& InLevel, APBDWorld* World)
{
	if (bSetUp) return;
	bSetUp = true;
	Id = InId;
	Level = &InLevel;
	// sizes from the web version: Sunshine's back is 0.41 tiles up, Daydream's 0.5
	const float R = Id == 0 ? 21 : 26;
	GetCapsuleComponent()->SetCapsuleSize(R, R);
	Back->SetBoxExtent(FVector(R * 0.85f, R * 0.85f, 3));
	Back->SetRelativeLocation(FVector(0, 0, R - 3));
	Model->SetRelativeLocation(FVector(0, 0, -R));
	Model->SetRelativeScale3D(FVector(Id == 0 ? 0.82f : 1.f));
	// Daydream is too big for cat-flaps, which block only the BigCat collision channel
	if (Id == 1) GetCapsuleComponent()->SetCollisionObjectType(ECC_GameTraceChannel1);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->GravityScale = InLevel.Gravity * PBD_TILE / 980.f;
	Move->JumpZVelocity = InLevel.JumpV * PBD_TILE;
	Move->MaxStepHeight = InLevel.Step * PBD_TILE;
	BaseWalkSpeed = Id == 0 ? 340 : 310;
	Move->MaxWalkSpeed = BaseWalkSpeed;
	BuildModel(World);
}

void APBDCat::BuildModel(APBDWorld* World)
{
	const FPBDCatLook& Look = Level->Cats[Id];
	const FLinearColor Eye = FPBDLevel::Hex(TEXT("#1d1a22")), Nose = FPBDLevel::Hex(TEXT("#d98a9a"));
	auto Part = [&](USceneComponent* Parent, UStaticMesh* Shape, const FVector& At, const FVector& Size, const FLinearColor& Col, const FRotator& Rot = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetStaticMesh(Shape);
		M->SetMaterial(0, World->Paint(Col));
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetupAttachment(Parent);
		M->SetRelativeLocation(At);
		M->SetRelativeRotation(Rot);
		M->SetRelativeScale3D(Size / 100.f);
		M->RegisterComponent();
		return M;
	};
	UStaticMesh* Ball = World->SphereMesh();
	UStaticMesh* Tube = World->CylinderMesh();
	// heights are measured up from the paws; the cat faces +X
	Part(Model, Ball, FVector(0, 0, 22), FVector(52, 32, 30), Look.Body);
	Part(Model, Ball, FVector(4, 0, 17), FVector(40, 26, 20), Look.Light);
	Part(Model, Ball, FVector(27, 0, 36), FVector(30, 30, 27), Look.Body);
	Part(Model, Ball, FVector(39, 0, 32), FVector(12, 17, 10), Look.Light);
	Part(Model, Ball, FVector(40, -6.5f, 39), FVector(5, 5, 6), Eye);
	Part(Model, Ball, FVector(40, 6.5f, 39), FVector(5, 5, 6), Eye);
	Part(Model, Ball, FVector(43, 0, 34), FVector(3, 4, 3), Nose);
	Part(Model, World->ConeMesh(), FVector(25, -8, 51), FVector(10, 10, 13), Look.Dark, FRotator(0, 0, -14));
	Part(Model, World->ConeMesh(), FVector(25, 8, 51), FVector(10, 10, 13), Look.Dark, FRotator(0, 0, 14));
	for (const FVector2D L : { FVector2D(14, -9), FVector2D(14, 9), FVector2D(-14, -9), FVector2D(-14, 9) })
		Part(Model, Tube, FVector(L.X, L.Y, 7), FVector(9, 9, 14), Look.Dark);
	if (Id == 0) // Sunshine's tabby stripes
		for (int32 I = -1; I <= 1; I++) Part(Model, World->CubeMesh(), FVector(I * 12 - 4, 0, 36), FVector(4, 26, 4), Look.Dark);
	// the scarf: a collar and a loose end
	Part(Model, Tube, FVector(17, 0, 29), FVector(26, 30, 7), Look.Scarf, FRotator(-55, 0, 0));
	Part(Model, World->CubeMesh(), FVector(19, 9, 21), FVector(5, 6, 14), Look.Scarf);
	// the tail, in three pieces that sway
	USceneComponent* TailRoot = NewObject<USceneComponent>(this);
	TailRoot->SetupAttachment(Model);
	TailRoot->SetRelativeLocation(FVector(-24, 0, 24));
	TailRoot->RegisterComponent();
	USceneComponent* Parent = TailRoot;
	for (int32 I = 0; I < 3; I++)
	{
		USceneComponent* Joint = NewObject<USceneComponent>(this);
		Joint->SetupAttachment(Parent);
		Joint->SetRelativeLocation(I == 0 ? FVector::ZeroVector : FVector(0, 0, 13));
		Joint->SetRelativeRotation(FRotator(I == 0 ? 50 : -18, 0, 0));
		Joint->RegisterComponent();
		Part(Joint, Tube, FVector(0, 0, 7), FVector(7, 7, 15), I == 2 ? Look.Dark : Look.Body);
		Parent = Joint;
		TailJoints.Add(Joint);
	}
}

float APBDCat::FeetZ() const
{
	return GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

bool APBDCat::OnPartnersBack() const
{
	const UActorComponent* Base = Cast<UActorComponent>(GetCharacterMovement()->GetMovementBaseObject());
	return Base && Base->GetOwner() == Partner;
}

void APBDCat::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// landing on a partner's back sticks for a moment, so a player still holding
	// the direction does not walk straight off again
	if (Hit.GetActor() == Partner)
	{
		Stick = 0.25f;
		GetCharacterMovement()->StopMovementImmediately();
	}
}

void APBDCat::Drive(const FVector2D& Input, float CamTurn, float CamZoom, float Dt)
{
	CamYaw += CamTurn * 130.f * Dt;
	CamDist = FMath::Clamp(CamDist + CamZoom * 400.f * Dt, 140.f, 800.f);
	if (Stick > 0 || Input.IsNearlyZero()) return;
	const FRotator Yaw(0, CamYaw, 0);
	AddMovementInput(Yaw.Vector(), Input.Y);
	AddMovementInput(FRotator(0, CamYaw + 90, 0).Vector(), Input.X);
}

void APBDCat::PressJump()
{
	JumpBuffer = 0.15f;
}

void APBDCat::PressUse()
{
	if (!HasAuthority()) { ServerUse(); return; }
	TryPullUp();
}

void APBDCat::ServerUse_Implementation()
{
	PressUse();
}

void APBDCat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(APBDCat, Id, COND_InitialOnly);
}

void APBDCat::BeginPlay()
{
	Super::BeginPlay();
	TrySetupFromGameState();
}

void APBDCat::TrySetupFromGameState()
{
	if (!bSetUp)
	{
		APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
		if (GS && GS->EnsureLevel()) Setup(Id, GS->Level, GS->World);
	}
	if (!Partner)
		for (TActorIterator<APBDCat> It(GetWorld()); It; ++It)
			if (*It != this) { Partner = *It; break; }
}

FVector APBDCat::SafeSpot() const
{
	if (SafeTile.X < 0) return GetActorLocation();
	return FPBDLevel::TileCentre(SafeTile.X, SafeTile.Y, SafeZ + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2);
}

bool APBDCat::TryPullUp()
{
	// the cat on high ground (a ledge, a roof, the mossy rocks) reaches down for its partner
	APBDCat* Up = FeetZ() > Partner->FeetZ() + 50 ? this : Partner->FeetZ() > FeetZ() + 50 ? Partner : nullptr;
	if (!Up) return false;
	APBDCat* Low = Up == this ? Partner : this;
	if (!Up->GetCharacterMovement()->IsMovingOnGround() || Up->OnPartnersBack() || !Low->GetCharacterMovement()->IsMovingOnGround()) return false;
	if (FVector::Dist2D(Up->GetActorLocation(), Low->GetActorLocation()) > 180) return false;
	const FIntPoint From = Low->Tile();
	FIntPoint Best(-1, -1);
	float BestD = 1e9f;
	for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
	{
		const FIntPoint T = From + D;
		if (FMath::Abs(Level->SurfaceOf(Level->At(T.X, T.Y)) * PBD_TILE - Up->FeetZ()) > 8) continue;
		const float Dist = FVector::Dist2D(FPBDLevel::TileCentre(T.X, T.Y), Up->GetActorLocation());
		if (Dist < BestD) { BestD = Dist; Best = T; }
	}
	if (Best.X < 0) return false;
	Low->PlaceOn(Best, Up->FeetZ());
	if (APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>())
		GS->Toast(FString::Printf(TEXT("%s pulls %s up!"), *Up->CatName(), *Low->CatName()));
	return true;
}

void APBDCat::PlaceOn(const FIntPoint& T, float SurfaceZ)
{
	SetActorLocation(FPBDLevel::TileCentre(T.X, T.Y, SurfaceZ + GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2), false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
}

void APBDCat::TrackSafeSpot()
{
	if (!GetCharacterMovement()->IsMovingOnGround() || OnPartnersBack()) return;
	const FIntPoint T = Tile();
	const TCHAR C = Level->At(T.X, T.Y);
	const float Surf = Level->SurfaceOf(C) * PBD_TILE;
	int32 Unused;
	if (FMath::Abs(FeetZ() - Surf) < 6 && !FString(TEXT("xe~_su-:")).FindChar(C, Unused)) { SafeTile = T; SafeZ = Surf; }
}

void APBDCat::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!bSetUp || !Partner) TrySetupFromGameState();
	if (!Level || !Partner) return;
	Arm->SetWorldRotation(FRotator(CamPitch, CamYaw, 0));
	Arm->TargetArmLength = CamDist;
	Stick = FMath::Max(0.f, Stick - Dt);
	if (TestWalk > 0 && Stick <= 0) { TestWalk -= Dt; AddMovementInput(FRotator(0, CamYaw, 0).Vector(), 1); }
	GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed * (OnPartnersBack() ? 0.45f : 1.f);

	if (JumpBuffer > 0)
	{
		JumpBuffer -= Dt;
		if (CanJump()) { Jump(); JumpBuffer = 0; }
	}

	// fell into a pit or an alley: scramble back up to the last safe spot
	if (HasAuthority() && FeetZ() < -150)
	{
		const FIntPoint T = SafeTile.X >= 0 ? SafeTile : Level->Spawns[Id];
		PlaceOn(T, SafeTile.X >= 0 ? SafeZ : 0);
		if (APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>())
			GS->Toast(FString::Printf(TEXT("Whoops! %s tumbles down and scrambles back up."), *CatName()));
	}
	if (HasAuthority()) TrackSafeSpot();

	// the tail sways more when the cat is running
	TailT += Dt * (2.f + GetVelocity().Size2D() / 80.f);
	for (int32 I = 0; I < TailJoints.Num(); I++)
	{
		FRotator R = TailJoints[I]->GetRelativeRotation();
		R.Roll = FMath::Sin(TailT - I * 0.7f) * (12 + I * 8);
		TailJoints[I]->SetRelativeRotation(R);
	}
}

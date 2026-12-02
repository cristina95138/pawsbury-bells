#include "PBDCat.h"
#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "PBDGameMode.h"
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
	Camera->PostProcessSettings.bOverride_DepthOfFieldFstop = true;
	Camera->PostProcessSettings.DepthOfFieldFstop = 2.8f;
	Camera->PostProcessSettings.bOverride_DepthOfFieldFocalDistance = true;
	Camera->PostProcessSettings.DepthOfFieldFocalDistance = 345.f;
	Camera->PostProcessBlendWeight = 1.f;
}

void APBDCat::Setup(int32 InId, const FPBDLevel& InLevel, APBDWorld* InWorld)
{
	if (bSetUp) return;
	bSetUp = true;
	Id = InId;
	Level = &InLevel;
	World = InWorld;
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
	BuildModel();
}

void APBDCat::BuildModel()
{
	const FPBDCatLook& Look = Level->Cats[Id];
	const FPBDPaint Fur(Look.Body, 0.06f, 0.12f, 0.9f), Belly(Look.Light, 0.04f, 0.12f, 0.9f), Dark(Look.Dark, 0.05f, 0.12f, 0.9f);
	const FPBDPaint Eye(TEXT("#1d1a22"), 0.f, 0.02f, 0.15f), Shine(TEXT("#ffffff"), 0.f, 0.02f, 0.2f, 1.f), Pink(TEXT("#e7a0ae"), 0.f), Iris(Id == 0 ? TEXT("#7fbf6a") : TEXT("#e8b84a"), 0.f, 0.02f, 0.2f, 0.3f);
	const FPBDPaint Scarf(Look.Scarf, 0.1f, 0.15f), Whisker(TEXT("#f4f0ea"), 0.f);
	UStaticMesh* Ball = World->SphereMesh();
	UStaticMesh* Tube = World->CylinderMesh();
	auto P = [&](USceneComponent* Parent, UStaticMesh* M, FVector At, FVector Size, const FPBDPaint& Pt, FRotator R = FRotator::ZeroRotator) { return World->Part(this, Parent, M, At, Size, Pt, R); };

	// heights are measured up from the paws; the cat faces +X
	P(Model, Ball, FVector(0, 0, 23), FVector(54, 33, 30), Fur);
	P(Model, Ball, FVector(4, 0, 18), FVector(40, 26, 20), Belly);
	P(Model, Ball, FVector(-14, 0, 24), FVector(30, 30, 28), Fur);
	Head = NewObject<USceneComponent>(this);
	Head->SetupAttachment(Model);
	Head->SetRelativeLocation(FVector(26, 0, 36));
	Head->RegisterComponent();
	P(Head, Ball, FVector(1, 0, 1), FVector(31, 33, 28), Fur);
	P(Head, Ball, FVector(10, -6, -4), FVector(12, 13, 11), Belly);
	P(Head, Ball, FVector(10, 6, -4), FVector(12, 13, 11), Belly);
	P(Head, Ball, FVector(16, 0, -1), FVector(4, 5, 3.5f), Pink);
	for (const float S : { -1.f, 1.f })
	{
		P(Head, Ball, FVector(12, S * 7, 4), FVector(6, 7, 8), Iris);
		P(Head, Ball, FVector(14, S * 7, 4), FVector(3.5f, 3, 6.5f), Eye);
		P(Head, Ball, FVector(15.5f, S * 6, 6), FVector(1.6f, 1.6f, 1.6f), Shine);
		P(Head, World->ConeMesh(), FVector(-1, S * 9, 16), FVector(12, 10, 14), Fur, FRotator(0, 0, S * 16));
		P(Head, World->ConeMesh(), FVector(0.5f, S * 9, 15.5f), FVector(7, 5, 9), Pink, FRotator(0, 0, S * 16));
		for (int32 W = 0; W < 2; W++)
			P(Head, Tube, FVector(14, S * 12, -3 + W * 2.5f), FVector(0.6f, 0.6f, 12), Whisker, FRotator(0, 0, S * (90 + W * 10 - 5)));
	}
	for (const FVector2D L : { FVector2D(15, -9), FVector2D(15, 9), FVector2D(-15, -9), FVector2D(-15, 9) })
	{
		USceneComponent* Hip = NewObject<USceneComponent>(this);
		Hip->SetupAttachment(Model);
		Hip->SetRelativeLocation(FVector(L.X, L.Y, 15));
		Hip->RegisterComponent();
		P(Hip, Tube, FVector(0, 0, -7), FVector(9, 9, 15), Id == 1 ? Dark : Fur);
		P(Hip, Ball, FVector(1.5f, 0, -14), FVector(11, 10, 6), Belly);
		Legs.Add(Hip);
	}
	if (Id == 0) // Sunshine's tabby stripes
		for (int32 I = -1; I <= 1; I++) P(Model, World->CubeMesh(), FVector(I * 11 - 2, 0, 37.5f), FVector(3, 24, 1.5f), Dark);
	// the scarf: a collar and a loose end
	P(Model, Tube, FVector(17, 0, 29), FVector(27, 31, 7), Scarf, FRotator(-55, 0, 0));
	P(Model, World->CubeMesh(), FVector(19, 9, 21), FVector(5, 6, 14), Scarf);
	// the tail, in three pieces that sway
	USceneComponent* TailRoot = NewObject<USceneComponent>(this);
	TailRoot->SetupAttachment(Model);
	TailRoot->SetRelativeLocation(FVector(-26, 0, 26));
	TailRoot->RegisterComponent();
	USceneComponent* Parent = TailRoot;
	for (int32 I = 0; I < 3; I++)
	{
		USceneComponent* Joint = NewObject<USceneComponent>(this);
		Joint->SetupAttachment(Parent);
		Joint->SetRelativeLocation(I == 0 ? FVector::ZeroVector : FVector(0, 0, 13));
		Joint->SetRelativeRotation(FRotator(I == 0 ? 50 : -18, 0, 0));
		Joint->RegisterComponent();
		P(Joint, Tube, FVector(0, 0, 7), FVector(7, 7, 15), I == 2 ? Dark : Fur);
		P(Joint, Ball, FVector(0, 0, 14), FVector(7, 7, 7), I == 2 ? Dark : Fur);
		Parent = Joint;
		TailJoints.Add(Joint);
	}
	CarryRoot = NewObject<USceneComponent>(this);
	CarryRoot->SetupAttachment(Model);
	CarryRoot->SetRelativeLocation(FVector(-4, 0, 46));
	CarryRoot->SetRelativeScale3D(FVector(0.65f));
	CarryRoot->RegisterComponent();
}

void APBDCat::ShowCarry()
{
	// the carried item rides on the cat's back
	if (ShownCarry == Carry || !World || !CarryRoot) return;
	TArray<USceneComponent*> Old;
	CarryRoot->GetChildrenComponents(true, Old);
	for (USceneComponent* C : Old) C->DestroyComponent();
	if (!Carry.IsEmpty()) World->ItemModel(this, CarryRoot, Carry);
	ShownCarry = Carry;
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

bool APBDCat::InCine() const
{
	const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
	return GS && GS->InCine();
}

bool APBDCat::InDialog() const
{
	const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
	return GS && GS->InDialog();
}

void APBDCat::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	// landing on a partner's back sticks for a moment, so a player still holding
	// the direction does not walk straight off again
	if (HasAuthority())
		if (APBDGameMode* GM = GetWorld()->GetAuthGameMode<APBDGameMode>()) GM->OnCatLanded(this, GetVelocity().Z);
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
	// everyone stands still while a villager is talking
	const APBDGameState* RGS = GetWorld()->GetGameState<APBDGameState>();
	if (Stick > 0 || Input.IsNearlyZero() || InDialog() || InCine() || (RGS && RGS->InRaceCountdown())) return;
	// standing in a treadwheel: run on the spot and turn it, instead of walking off (jump to hop out)
	if (Level && Level->At(Tile().X, Tile().Y) == TEXT('w') && GetCharacterMovement()->IsMovingOnGround() && FeetZ() < 30)
	{
		WheelSeenAt = GetWorld()->GetTimeSeconds();
		return;
	}
	const FRotator Yaw(0, CamYaw, 0);
	AddMovementInput(Yaw.Vector(), Input.Y);
	AddMovementInput(FRotator(0, CamYaw + 90, 0).Vector(), Input.X);
}

void APBDCat::Look(float DYaw, float DPitch, float DZoom)
{
	CamYaw += DYaw;
	CamPitch = FMath::Clamp(CamPitch + DPitch, -75.f, -4.f);
	CamDist = FMath::Clamp(CamDist + DZoom, 140.f, 900.f);
}

void APBDCat::PressJump()
{
	// jump also moves a conversation along
	if (InDialog()) { PressUse(); return; }
	if (InCine()) return;
	JumpBuffer = 0.15f;
}

void APBDCat::PressUse()
{
	if (!HasAuthority()) { ServerUse(); return; }
	if (APBDGameMode* GM = GetWorld()->GetAuthGameMode<APBDGameMode>()) GM->Interact(this);
}

void APBDCat::ServerUse_Implementation()
{
	PressUse();
}

void APBDCat::PressReset()
{
	if (!HasAuthority()) { ServerReset(); return; }
	if (APBDGameMode* GM = GetWorld()->GetAuthGameMode<APBDGameMode>()) GM->ResetCrates(this);
}

void APBDCat::Launch(const FVector& Velocity)
{
	// a cat played on another computer moves itself there, so it has to be launched there too,
	// or its own movement would pull it back to the ground
	LaunchCharacter(Velocity, false, true);
	if (HasAuthority() && !IsLocallyControlled() && GetController()) ClientLaunch(Velocity);
}

void APBDCat::ClientLaunch_Implementation(FVector Velocity)
{
	LaunchCharacter(Velocity, false, true);
}

void APBDCat::ServerSetWheel_Implementation(bool bOn)
{
	bOnWheel = bOn;
}

void APBDCat::ServerReset_Implementation()
{
	PressReset();
}

void APBDCat::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(APBDCat, Id, COND_InitialOnly);
	DOREPLIFETIME(APBDCat, Carry);
	DOREPLIFETIME(APBDCat, bOnWheel);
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

bool APBDCat::CanPullUp(const APBDCat*& OutUp, const APBDCat*& OutLow, FIntPoint& OutTile) const
{
	// the cat on high ground (a ledge, a roof, the mossy rocks) reaches down for its partner
	if (!Partner || !Level) return false;
	const APBDCat* Up = FeetZ() > Partner->FeetZ() + 50 ? this : Partner->FeetZ() > FeetZ() + 50 ? Partner : nullptr;
	if (!Up) return false;
	const APBDCat* Low = Up == this ? Partner : this;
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
	OutUp = Up;
	OutLow = Low;
	OutTile = Best;
	return true;
}

bool APBDCat::TryPullUp()
{
	const APBDCat* CUp = nullptr;
	const APBDCat* CLow = nullptr;
	FIntPoint Best;
	if (!CanPullUp(CUp, CLow, Best)) return false;
	APBDCat* Up = const_cast<APBDCat*>(CUp);
	APBDCat* Low = const_cast<APBDCat*>(CLow);
	Low->PlaceOn(Best, Up->FeetZ());
	if (APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>())
	{
		GS->Toast(FString::Printf(TEXT("%s pulls %s up!"), *Up->CatName(), *Low->CatName()));
		GS->Burst(Low->GetActorLocation(), FLinearColor(1.f, 0.95f, 0.82f), 8);
	}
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
	// keep the cat in focus at whatever distance the camera ends up
	Camera->PostProcessSettings.DepthOfFieldFocalDistance = FVector::Dist(Camera->GetComponentLocation(), GetActorLocation());
	Stick = FMath::Max(0.f, Stick - Dt);
	if (TestWalk > 0 && Stick <= 0) { TestWalk -= Dt; AddMovementInput(FRotator(0, CamYaw, 0).Vector(), 1); }
	GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed * (OnPartnersBack() ? 0.45f : 1.f);
	if (Carry.IsEmpty()) bToldFull = false;
	ShowCarry();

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
	// a cat whose player left stops where it is, instead of trotting on the spot
	if (HasAuthority() && !GetController() && TestWalk <= 0 && !GetVelocity().IsNearlyZero() && GetCharacterMovement()->IsMovingOnGround())
		GetCharacterMovement()->StopMovementImmediately();

	// the player controlling this cat says whether it is running in a treadwheel
	if (IsLocallyControlled() || (HasAuthority() && !GetController()))
	{
		const bool bWheel = GetWorld()->GetTimeSeconds() - WheelSeenAt < 0.15 && GetCharacterMovement()->IsMovingOnGround();
		if (bWheel != bOnWheel) { bOnWheel = bWheel; if (!HasAuthority()) ServerSetWheel(bWheel); }
	}
	// legs trot, the body bobs and the tail sways more when the cat is running (or running in a wheel)
	const float Speed = bOnWheel ? 320.f : GetVelocity().Size2D();
	const bool bAir = GetCharacterMovement()->IsFalling();
	WalkT += Dt * Speed / 22.f;
	const float Stride = bAir ? 0 : FMath::Clamp(Speed / 300.f, 0.f, 1.f) * 34;
	for (int32 I = 0; I < Legs.Num(); I++)
	{
		const float Phase = (I == 0 || I == 3) ? 0 : PI;
		Legs[I]->SetRelativeRotation(FRotator(bAir ? (I < 2 ? -30 : 30) : FMath::Sin(WalkT + Phase) * Stride, 0, 0));
	}
	float Lift = 0;
	if (const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>(); GS && GS->InCine())
	{
		// the bell's magic: both cats float up in a slow spin, trailing sparkles
		const float Since = GS->GetServerWorldTimeSeconds() - GS->BellRungAt;
		Lift = FMath::Sin(FMath::Clamp(Since / 6.2f, 0.f, 1.f) * PI) * 210 * (Id ? 0.95f : 1.f);
		Spin += Dt * (Id ? -70 : 70);
		if (World && FMath::FRand() < Dt * 7) World->Burst(GetActorLocation() + FVector(0, 0, Lift + 20), FMath::FRand() < 0.5f ? FLinearColor(1.f, 0.84f, 0.42f) : FLinearColor(1.f, 0.95f, 0.75f), 3);
	}
	else Spin = FMath::FInterpTo(Spin, 0.f, Dt, 6.f);
	Model->SetRelativeRotation(FRotator(0, Spin, 0));
	Model->SetRelativeLocation(FVector(0, 0, -GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + Lift + FMath::Abs(FMath::Sin(WalkT)) * Stride * 0.08f));
	if (Head) Head->SetRelativeRotation(FRotator(FMath::Sin(TailT * 0.4f) * 3, FMath::Sin(TailT * 0.23f) * 6, 0));
	TailT += Dt * (2.f + Speed / 80.f);
	for (int32 I = 0; I < TailJoints.Num(); I++)
	{
		FRotator R = TailJoints[I]->GetRelativeRotation();
		R.Roll = FMath::Sin(TailT - I * 0.7f) * (12 + I * 8);
		TailJoints[I]->SetRelativeRotation(R);
	}
}

#include "PortalProjectCharacter.h"
#include "Portal.h"
#include "PortalGun.h"
#include "PortalProjectUtility.h"

#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"

DEFINE_LOG_CATEGORY(LogTemplateCharacter);

APortalProjectCharacter::APortalProjectCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	// Some initializing code done by UE5
	{
		// Set size for collision capsule
		GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);

		bUseControllerRotationPitch = false;
		bUseControllerRotationYaw = true;
		bUseControllerRotationRoll = true;

		// Configure character movement
		GetCharacterMovement()->bOrientRotationToMovement = false;
		GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

		// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
		// instead of recompiling to adjust them
		GetCharacterMovement()->JumpZVelocity = 500.f;
		GetCharacterMovement()->AirControl = 0.35f;
		GetCharacterMovement()->MaxWalkSpeed = 500.f;
		GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
		GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
		GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	}

	// Initializing Eye camera
	{
		this->EyeCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
		this->EyeCamera->SetupAttachment(this->RootComponent);

		this->EyeCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 80.0f));
		this->EyeCamera->bUsePawnControlRotation = true;
	}

	// Maintain Axis FOV
	{
		this->GetCamera()->bOverrideAspectRatioAxisConstraint = true;
		this->GetCamera()->AspectRatioAxisConstraint = AspectRatio_MajorAxisFOV;
	}

}



void APortalProjectCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void APortalProjectCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void APortalProjectCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void APortalProjectCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}



void APortalProjectCharacter::TeleportActor(APortal* pPortal)
{
	if (this->Tags.Contains(FName("Clone"))) return;

	// Handle Clone Behavior
	if (AActor* pClone = pPortal->GetClone(this))
	{
		TArray<UPrimitiveComponent*> PrimitiveComponentHidden;

		TInlineComponentArray<UPrimitiveComponent*> PrimitiveList(pClone);
		for (UPrimitiveComponent* pPrimitiveComponent : PrimitiveList)
		{
			if (!IsValid(pPrimitiveComponent) || pPrimitiveComponent->bHiddenInGame) continue;

			PrimitiveComponentHidden.Add(pPrimitiveComponent);
		}

		for (UPrimitiveComponent* pPrimitiveComponent : PrimitiveComponentHidden)
		{

			// Hide Component This Frame
			pPrimitiveComponent->SetRenderInMainPass(false);
			pPrimitiveComponent->SetHiddenInGame(true, true);
			pPrimitiveComponent->MarkRenderStateDirty();

			// Show Component Next Frame
			pClone->GetWorldTimerManager().SetTimerForNextTick(
				[pPrimitiveComponent]()
				{
					pPrimitiveComponent->SetRenderInMainPass(true);
					pPrimitiveComponent->SetHiddenInGame(false, true);
					pPrimitiveComponent->MarkRenderStateDirty();
				}
			);
		}
	}

	// Teleport Character
	{
		FVector OppositeCharacterLocation = PortalProjectUtility::GetTransformedLocation(
			this->GetActorLocation(),
			pPortal->GetActorTransform(),
			pPortal->GetLinkedPortal()->GetActorTransform()
		);

		FRotator OppositeControllerRotation = PortalProjectUtility::GetTransformedQuat(
			this->GetController()->GetControlRotation().Quaternion(),
			pPortal->GetActorTransform(),
			pPortal->GetLinkedPortal()->GetActorTransform()
		).Rotator();

		OppositeControllerRotation.Roll = 0;

		this->SetActorLocation(OppositeCharacterLocation);
		this->GetController()->SetControlRotation(OppositeControllerRotation);
	}

	// Handle Physics
	this->handlePhysics(pPortal);

	return;
}

FVector APortalProjectCharacter::GetPivotLocation() const
{
	return this->GetCamera()->GetComponentLocation();
}



void APortalProjectCharacter::SpawnPortalGun()
{
	if (IsValid(this->PortalGun)) return;

	this->PortalGun = this->GetWorld()->SpawnActor<APortalGun>(APortalGun::StaticClass());
	this->PortalGun->GetMesh()->AttachToComponent(this->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName("hand_rSocket"));

	return;
}

void APortalProjectCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Spawn Portal Gun & Attach To Player
	this->SpawnPortalGun();

	// Initializing Camera's Projection Matrix
	{
		UCameraComponent* pCamera = this->GetCamera();
		FIntPoint ViewportSize = GEngine->GameViewport->Viewport->GetSizeXY();

		const float Aspect = (float)ViewportSize.X / (float)ViewportSize.Y;
		const float FOV = FMath::DegreesToRadians(pCamera->FirstPersonFieldOfView);
		const float NearZ = 0.1f;
		const float FarZ = 1000000.0f;

		const float X = 1.0f / FMath::Tan(FOV / 2);
		const float Y = X * Aspect;
		const float A = NearZ / (NearZ - FarZ);
		const float B = (FarZ * NearZ) / (FarZ - NearZ);

		FMatrix M = FMatrix::Identity;
		M.M[0][0] = X;   M.M[0][1] = 0;   M.M[0][2] = 0;      M.M[0][3] = 0;
		M.M[1][0] = 0;   M.M[1][1] = Y;   M.M[1][2] = 0;      M.M[1][3] = 0;
		M.M[2][0] = 0;   M.M[2][1] = 0;   M.M[2][2] = A;      M.M[2][3] = 1;
		M.M[3][0] = 0;   M.M[3][1] = 0;   M.M[3][2] = B;      M.M[3][3] = 0;

		this->m_ProjectionMatrix = M;
	}


	return;
}

void APortalProjectCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	this->restoreCameraRotation(DeltaTime);

	return;
}

void APortalProjectCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {

		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APortalProjectCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &APortalProjectCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &APortalProjectCharacter::Look);
	}
	else
	{
		UE_LOG(LogTemplateCharacter, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void APortalProjectCharacter::handlePhysics(const APortal* pPortal)
{
	// Transform Velocity
	{
		UPawnMovementComponent* pMovementComponent = this->GetMovementComponent();

		FVector OldVelocity = pMovementComponent->Velocity;
		FVector NewVelocity = PortalProjectUtility::GetTransformedVector(OldVelocity,
			pPortal->GetActorTransform(), pPortal->GetLinkedPortal()->GetActorTransform()
		);

		pMovementComponent->Velocity = NewVelocity;
	}

	return;
}

void APortalProjectCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void APortalProjectCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}



void APortalProjectCharacter::restoreCameraRotation(float DeltaTime)
{

	const float ROTATION_SPEED = 200.0f;

	// Smoothly Correct Controller Rotation, Roll = 0.0f;
	{
		FRotator ControllerRotator = this->GetController()->GetControlRotation();
		ControllerRotator.Roll = PortalProjectUtility::GetSmoothValue(ControllerRotator.Roll, 0.0f, DeltaTime, ROTATION_SPEED);
		this->GetController()->SetControlRotation(ControllerRotator);
	}

	// Smoothly Correct Character Rotation, Roll = 0.0f, Pitch = 0.0f;
	{
		FRotator CharacterRotator = this->GetActorRotation();

		CharacterRotator.Roll = PortalProjectUtility::GetSmoothValue(CharacterRotator.Roll, 0.0f, DeltaTime, ROTATION_SPEED);
		CharacterRotator.Pitch = PortalProjectUtility::GetSmoothValue(CharacterRotator.Pitch, 0.0f, DeltaTime, ROTATION_SPEED);

		this->SetActorRotation(CharacterRotator);
	}

	return;
}

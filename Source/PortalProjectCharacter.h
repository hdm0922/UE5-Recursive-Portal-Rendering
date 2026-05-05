#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "PortalInteractable.h"
#include "Logging/LogMacros.h"
#include "PortalProjectCharacter.generated.h"

class APortal;
class APortalGun;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

UCLASS(abstract)
class APortalProjectCharacter : public ACharacter, public IPortalInteractable
{
	GENERATED_BODY()

public:

	APortalProjectCharacter();

	// ACharacter
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoMove(float Right, float Forward);
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoLook(float Yaw, float Pitch);
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpStart();
	UFUNCTION(BlueprintCallable, Category = "Input")
	virtual void DoJumpEnd();



	// IPortalInteractable
	virtual void TeleportActor(APortal* pPortal) override;
	virtual FVector GetPivotLocation() const override;


	UCameraComponent* GetCamera() const { return this->EyeCamera; }
	APortalGun* GetPortalGun() const { return this->PortalGun; }
	FMatrix GetMatrix_Projection() const { return this->m_ProjectionMatrix; }

	void SpawnPortalGun();

protected:

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	// ACharacter
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// IPortalInteractable
	virtual void handlePhysics(const APortal* pPortal) override;

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

private:

	void restoreCameraRotation(float DeltaTime);

protected:

	// ACharacter
	UInputAction* JumpAction;
	UInputAction* MoveAction;
	UInputAction* LookAction;
	UInputAction* MouseLookAction;
	UInputAction* InteractAction;

	UCameraComponent* EyeCamera;
	APortalGun* PortalGun;

private:

	FMatrix m_ProjectionMatrix;
};
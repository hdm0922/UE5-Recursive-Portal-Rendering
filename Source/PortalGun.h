#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PortalGun.generated.h"

class USkeletalMeshComponent;

UCLASS()
class PORTALPROJECT_API APortalGun : public AActor
{
	GENERATED_BODY()

public:

	APortalGun();

protected:

	virtual void BeginPlay() override;

public:

	virtual void Tick(float DeltaTime) override;

	USkeletalMeshComponent* GetMesh() const { return this->Mesh; }

private:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = Mesh, meta = (AllowPrivateAccess = "true"))
	USkeletalMeshComponent* Mesh;
};

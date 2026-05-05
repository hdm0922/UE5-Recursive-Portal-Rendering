#include "PortalGun.h"

APortalGun::APortalGun()
{
	PrimaryActorTick.bCanEverTick = true;
	
	USkeletalMesh* PortalGunMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Assets/PortalGun/Mesh/SK_FPGun.SK_FPGun"))

	if (PortalGunMesh)
	{
		this->Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
		this->SetRootComponent(this->Mesh);

		this->Mesh->SetSkeletalMesh(PortalGunMesh);
		this->Mesh->MarkRenderStateDirty();
	}

}

void APortalGun::BeginPlay()
{
	Super::BeginPlay();

	return;
}

void APortalGun::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	return;
}


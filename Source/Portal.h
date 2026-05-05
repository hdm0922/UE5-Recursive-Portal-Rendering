#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Portal.generated.h"

class UBoxComponent;
class USceneCaptureComponent2D;
class UStaticMeshComponent;
class UTextureRenderTarget2D;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS()
class PORTALPROJECT_API APortal : public AActor
{
	GENERATED_BODY()

public:

	APortal();

	virtual void Tick(float DeltaTime) override;

	APortal* GetLinkedPortal() const { return this->m_pLinkedPortal; }
	FVector GetPortalNormal() const { return this->GetActorUpVector(); }
	UStaticMeshComponent* GetPortalSurface() const { return this->m_pPortalSurface; }
	UStaticMeshComponent* GetPortalFrame() const { return this->m_pPortalFrame; }

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnOverlapBegin_PortalCollider(
		UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
		bool bFromSweep, const FHitResult& SweepResult
	);

	UFUNCTION()
	void OnOverlapEnd_PortalCollider(
		UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex
	);

private:

	void captureSceneRecursive();
	void synchronizeClones();
	void teleportActors();

	bool isOnScreen(const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix) const;
	bool isOverlapBeginValid(AActor* pActor) const;

	void   registerClone(AActor* pActor);
	void unregisterClone(AActor* pActor);
	void   registerActor(AActor* pActor);
	void unregisterActor(AActor* pActor);

	AActor* createClone(AActor* pActor);

private:

	static TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<AActor>> CloneMap;

	APortal* m_pLinkedPortal;

	UStaticMeshComponent* m_pPortalSurface;
	UStaticMeshComponent* m_pPortalBackface;
	UStaticMeshComponent* m_pPortalFrame;
	UStaticMeshComponent* m_pPortalBoundary;

	UBoxComponent* m_pPortalCollider;

	USceneCaptureComponent2D* m_pPortalCamera_Scene_Depth1;
	USceneCaptureComponent2D* m_pPortalCamera_Scene_Depth2;
	USceneCaptureComponent2D* m_pPortalCamera_AllowOverwrite;

	UTextureRenderTarget2D* m_pPortalRenderTarget_Scene_Depth1;
	UTextureRenderTarget2D* m_pPortalRenderTarget_Scene_Depth2;
	UTextureRenderTarget2D* m_pPortalRenderTarget_AllowOverwrite_Depth1;
	UTextureRenderTarget2D* m_pPortalRenderTarget_AllowOverwrite_Depth2;

	UMaterialInterface* m_pPortalMaterialInterface;
	UMaterialInstanceDynamic* m_pPortalMaterialDynamic;

	TSet<AActor*> m_OverlappingActors;
};
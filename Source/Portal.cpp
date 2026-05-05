#include "Portal.h"
#include "PortalGun.h"
#include "PortalInteractable.h"
#include "PortalProjectCharacter.h"
#include "PortalProjectUtility.h"

#include "Camera/CameraComponent.h"

#include "Components/BoxComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"

#include "Engine/GameViewportClient.h"
#include "Engine/TextureRenderTarget2D.h"

#include "Kismet/KismetRenderingLibrary.h"

TMap<TWeakObjectPtr<AActor>, TWeakObjectPtr<AActor>> APortal::CloneMap;

APortal::APortal()
{
	PrimaryActorTick.bCanEverTick = true;
	this->RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root Component"));

	// Load assets needed
	static ConstructorHelpers::FObjectFinder<UStaticMesh>			SM_PortalSurface(TEXT("/Game/Assets/StaticMesh/SM_PortalSurface"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh>			SM_PortalFrame(TEXT("/Game/Assets/StaticMesh/SM_PortalFrame"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh>			SM_PortalCollider(TEXT("/Game/Assets/StaticMesh/SM_PortalCollider"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface>	MAT_Portal(TEXT("/Game/Assets/Material/MAT_Portal"));

	// Create Portal Surface
	{
		this->m_pPortalSurface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Portal Surface"));
		this->m_pPortalSurface->SetupAttachment(this->RootComponent);

		if (SM_PortalSurface.Succeeded()) this->m_pPortalSurface->SetStaticMesh(SM_PortalSurface.Object);

		this->m_pPortalSurface->SetCollisionResponseToAllChannels(ECR_Ignore);
		this->m_pPortalSurface->SetRelativeScale3D(FVector(1.5f, 1.0f, 1.0f));
	}

	// Create Portal Backface
	{
		this->m_pPortalBackface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Portal Backface"));
		this->m_pPortalBackface->SetupAttachment(this->m_pPortalSurface);

		if (SM_PortalSurface.Succeeded()) this->m_pPortalBackface->SetStaticMesh(SM_PortalSurface.Object);

		this->m_pPortalBackface->SetCollisionResponseToAllChannels(ECR_Ignore);
		this->m_pPortalBackface->SetRelativeLocation(FVector(0.0f, 0.0f, -20.0f));
	}

	// Create Portal Frame
	{
		this->m_pPortalFrame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Portal Frame"));
		this->m_pPortalFrame->SetupAttachment(this->m_pPortalSurface);

		if (SM_PortalFrame.Succeeded()) this->m_pPortalFrame->SetStaticMesh(SM_PortalFrame.Object);

		this->m_pPortalFrame->SetCollisionResponseToAllChannels(ECR_Ignore);
	}

	// Create Portal Boundary
	{
		this->m_pPortalBoundary = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Portal Collider"));
		this->m_pPortalBoundary->SetupAttachment(this->RootComponent);

		if (SM_PortalCollider.Succeeded()) this->m_pPortalBoundary->SetStaticMesh(SM_PortalCollider.Object);

		this->m_pPortalBoundary->SetRelativeRotation(FRotator(90, 0, 0));
		this->m_pPortalBoundary->SetRelativeScale3D(FVector(0.1f, 1.0f, 1.5f));

		this->m_pPortalBoundary->SetHiddenInGame(true);
	}

	// Create Portal Collider
	{
		this->m_pPortalCollider = CreateDefaultSubobject<UBoxComponent>(TEXT("Portal Collider"));
		this->m_pPortalCollider->SetupAttachment(this->m_pPortalSurface);

		this->m_pPortalCollider->SetRelativeLocation(FVector(0.0f, 0.0f, -90.0f));
		this->m_pPortalCollider->SetRelativeScale3D(FVector(3.0f, 3.0f, 3.0f));
		this->m_pPortalCollider->SetCollisionResponseToChannel(ECollisionChannel::ECC_Visibility, ECollisionResponse::ECR_Block);

		this->m_pPortalCollider->OnComponentBeginOverlap.AddDynamic(this, &APortal::OnOverlapBegin_PortalCollider);
		this->m_pPortalCollider->OnComponentEndOverlap.AddDynamic(this, &APortal::OnOverlapEnd_PortalCollider);
	}

	// Create Portal Cameras
	{
		TFunction<void(USceneCaptureComponent2D*, bool)> InitializePortalCamera =
			[](USceneCaptureComponent2D* pCamera, bool bCaptureOnlyPortal)
			{
				pCamera->bEnableClipPlane = true;
				pCamera->bCaptureEveryFrame = false;
				pCamera->bCaptureOnMovement = false;
				pCamera->bAlwaysPersistRenderingState = true;

				pCamera->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
				pCamera->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;

				pCamera->CompositeMode = ESceneCaptureCompositeMode::SCCM_Overwrite;

				pCamera->CaptureSource = bCaptureOnlyPortal ?
					ESceneCaptureSource::SCS_SceneDepth :
					ESceneCaptureSource::SCS_SceneColorSceneDepth;

				pCamera->PrimitiveRenderMode = bCaptureOnlyPortal ?
					ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList :
					ESceneCapturePrimitiveRenderMode::PRM_RenderScenePrimitives;
			};

		this->m_pPortalCamera_Scene_Depth1 = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera_Scene_Depth1"));
		this->m_pPortalCamera_Scene_Depth2 = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera_Scene_Depth2"));
		this->m_pPortalCamera_AllowOverwrite = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Camera_AllowOverwrite"));

		this->m_pPortalCamera_Scene_Depth1->SetupAttachment(this->RootComponent);
		this->m_pPortalCamera_Scene_Depth2->SetupAttachment(this->RootComponent);
		this->m_pPortalCamera_AllowOverwrite->SetupAttachment(this->RootComponent);

		InitializePortalCamera(this->m_pPortalCamera_Scene_Depth1, false);
		InitializePortalCamera(this->m_pPortalCamera_Scene_Depth2, false);
		InitializePortalCamera(this->m_pPortalCamera_AllowOverwrite, true);
	}

	// Create Material Interface
	if (MAT_Portal.Succeeded())
	{
		this->m_pPortalMaterialInterface = MAT_Portal.Object;
	}

}



void APortal::OnOverlapBegin_PortalCollider(
	UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex,
	bool bFromSweep, const FHitResult& SweepResult
)
{
	if (!this->isOverlapBeginValid(OtherActor)) return;

	this->registerActor(OtherActor);
	this->registerClone(OtherActor);

	return;
}

void APortal::OnOverlapEnd_PortalCollider(
	UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex
)
{
	if (!this->m_OverlappingActors.Contains(OtherActor)) return;

	this->unregisterClone(OtherActor);
	this->unregisterActor(OtherActor);

	return;
}



void APortal::BeginPlay()
{
	Super::BeginPlay();

	this->SetTickGroup(ETickingGroup::TG_PostUpdateWork);

	// Create Render Targets & Bind To Portal Cameras
	{
		FIntPoint					ViewportSize = GEngine->GameViewport->Viewport->GetSizeXY();
		FLinearColor				ClearColor = FLinearColor::Black;
		ETextureRenderTargetFormat	RenderTargetFormat_Scene = ETextureRenderTargetFormat::RTF_RGBA16f;
		ETextureRenderTargetFormat	RenderTargetFormat_AllowOverwrite = ETextureRenderTargetFormat::RTF_R16f;

		this->m_pPortalRenderTarget_Scene_Depth1 = UKismetRenderingLibrary::CreateRenderTarget2D(this, ViewportSize.X, ViewportSize.Y, RenderTargetFormat_Scene, ClearColor, false, true);
		this->m_pPortalRenderTarget_Scene_Depth2 = UKismetRenderingLibrary::CreateRenderTarget2D(this, ViewportSize.X, ViewportSize.Y, RenderTargetFormat_Scene, ClearColor, false, true);
		this->m_pPortalRenderTarget_AllowOverwrite_Depth1 = UKismetRenderingLibrary::CreateRenderTarget2D(this, ViewportSize.X, ViewportSize.Y, RenderTargetFormat_AllowOverwrite, ClearColor, false, true);
		this->m_pPortalRenderTarget_AllowOverwrite_Depth2 = UKismetRenderingLibrary::CreateRenderTarget2D(this, ViewportSize.X, ViewportSize.Y, RenderTargetFormat_AllowOverwrite, ClearColor, false, true);

		this->m_pPortalCamera_Scene_Depth1->TextureTarget = this->m_pPortalRenderTarget_Scene_Depth1;
		this->m_pPortalCamera_Scene_Depth2->TextureTarget = this->m_pPortalRenderTarget_Scene_Depth2;
	}

	// Create Dynamic Material Instance
	{
		this->m_pPortalMaterialDynamic = UMaterialInstanceDynamic::Create(this->m_pPortalMaterialInterface, this);
		this->m_pPortalMaterialDynamic->SetTextureParameterValue(FName("Scene_Depth1"), this->m_pPortalRenderTarget_Scene_Depth1);
		this->m_pPortalMaterialDynamic->SetTextureParameterValue(FName("Scene_Depth2"), this->m_pPortalRenderTarget_Scene_Depth2);
		this->m_pPortalMaterialDynamic->SetTextureParameterValue(FName("AllowOverwrite_Depth1"), this->m_pPortalRenderTarget_AllowOverwrite_Depth1);
		this->m_pPortalMaterialDynamic->SetTextureParameterValue(FName("AllowOverwrite_Depth2"), this->m_pPortalRenderTarget_AllowOverwrite_Depth2);

		this->m_pPortalSurface->SetMaterial(0, this->m_pPortalMaterialDynamic);
		this->m_pPortalBackface->SetMaterial(0, this->m_pPortalMaterialDynamic);
	}

	// Set Camera Clip Plane
	{
		this->m_pPortalCamera_Scene_Depth1->ClipPlaneNormal = this->m_pLinkedPortal->GetPortalNormal();
		this->m_pPortalCamera_Scene_Depth1->ClipPlaneBase = this->m_pLinkedPortal->GetActorLocation();

		this->m_pPortalCamera_Scene_Depth2->ClipPlaneNormal = this->m_pLinkedPortal->GetPortalNormal();
		this->m_pPortalCamera_Scene_Depth2->ClipPlaneBase = this->m_pLinkedPortal->GetActorLocation();
	}

	// Other Initializations
	{
		APortal::CloneMap.Empty();

		APortalProjectCharacter* pCharacter = PortalProjectUtility::GetPlayerCharacter(this->GetWorld(), 0);

		pCharacter->SpawnPortalGun();

		this->m_pPortalCamera_Scene_Depth2->HideComponent(pCharacter->GetMesh());
		this->m_pPortalCamera_Scene_Depth2->HideComponent(this->m_pPortalSurface);
		this->m_pPortalCamera_Scene_Depth2->HideComponent(this->m_pPortalBackface);

		this->m_pPortalCamera_AllowOverwrite->ShowOnlyActors.Add(this);
	}

	return;
}



void APortal::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsValid(this->m_pLinkedPortal)) return;

	this->captureSceneRecursive();
	this->teleportActors();
	this->synchronizeClones();

	return;
}

void APortal::captureSceneRecursive()
{

	// Compute Camera Transforms
	FTransform CameraTransformArray[4];
	{
		APortalProjectCharacter* pPlayerCharacter = PortalProjectUtility::GetPlayerCharacter(this->GetWorld(), 0);

		CameraTransformArray[0] = pPlayerCharacter->GetCamera()->GetComponentTransform();
		CameraTransformArray[1] = PortalProjectUtility::GetOppositeTransform(CameraTransformArray[0], this->GetActorTransform(), this->m_pLinkedPortal->GetActorTransform());
		CameraTransformArray[2] = PortalProjectUtility::GetOppositeTransform(CameraTransformArray[1], this->GetActorTransform(), this->m_pLinkedPortal->GetActorTransform());
		CameraTransformArray[3] = PortalProjectUtility::GetOppositeTransform(CameraTransformArray[2], this->GetActorTransform(), this->m_pLinkedPortal->GetActorTransform());
	}

	// Compute Matricies : M, V, P
	FMatrix ModelMatrix;
	FMatrix ViewMatrix[4] = {};
	FMatrix ProjectionMatrix;
	{
		// Model
		ModelMatrix = this->m_pPortalSurface->GetComponentTransform().ToMatrixNoScale();

		// View
		const FMatrix AxisReplacement =
		{
			{0.0, 0.0, 1.0, 0.0},
			{1.0, 0.0, 0.0, 0.0},
			{0.0, 1.0, 0.0, 0.0},
			{0.0, 0.0, 0.0, 1.0},
		};

		ViewMatrix[0] = CameraTransformArray[0].ToMatrixNoScale().InverseFast() * AxisReplacement;
		ViewMatrix[1] = CameraTransformArray[1].ToMatrixNoScale().InverseFast() * AxisReplacement;
		ViewMatrix[2] = CameraTransformArray[2].ToMatrixNoScale().InverseFast() * AxisReplacement;
		ViewMatrix[3] = CameraTransformArray[3].ToMatrixNoScale().InverseFast() * AxisReplacement;

		// Projection
		ProjectionMatrix = PortalProjectUtility::GetPlayerCharacter(this->GetWorld(), 0)->GetMatrix_Projection();
	}

	// Return If Portal Is Hidden In Player's View
	if (!this->isOnScreen(ViewMatrix[0], ProjectionMatrix)) return;

	// Compute Homography Matrix
	FMatrix Homography;
	{
		FVector4 PortalVertex_Local[4] =
		{
			FVector4(-150.0f,  100.0f, 0.0f, 1.0f),
			FVector4( 150.0f,  100.0f, 0.0f, 1.0f),
			FVector4( 150.0f, -100.0f, 0.0f, 1.0f),
			FVector4(-150.0f, -100.0f, 0.0f, 1.0f)
		};

		// Use Second Depth As Outer UV, Third Depth As Inner UV
		FMatrix MV2P = ModelMatrix * ViewMatrix[2] * ProjectionMatrix;
		FMatrix MV3P = ModelMatrix * ViewMatrix[3] * ProjectionMatrix;

		FVector2D ScreenUV_Outer[4] =
		{
			PortalProjectUtility::ClipToScreenUV(MV2P.TransformFVector4(PortalVertex_Local[0])),
			PortalProjectUtility::ClipToScreenUV(MV2P.TransformFVector4(PortalVertex_Local[1])),
			PortalProjectUtility::ClipToScreenUV(MV2P.TransformFVector4(PortalVertex_Local[2])),
			PortalProjectUtility::ClipToScreenUV(MV2P.TransformFVector4(PortalVertex_Local[3])),

		};

		FVector2D ScreenUV_Inner[4] =
		{
			PortalProjectUtility::ClipToScreenUV(MV3P.TransformFVector4(PortalVertex_Local[0])),
			PortalProjectUtility::ClipToScreenUV(MV3P.TransformFVector4(PortalVertex_Local[1])),
			PortalProjectUtility::ClipToScreenUV(MV3P.TransformFVector4(PortalVertex_Local[2])),
			PortalProjectUtility::ClipToScreenUV(MV3P.TransformFVector4(PortalVertex_Local[3])),

		};

		Homography = PortalProjectUtility::ComputeHomography3x3(ScreenUV_Inner, ScreenUV_Outer);
	}

	// Send Parameters To Material
	{
		TFunction<void(UMaterialInstanceDynamic*, const FMatrix&, const FString&)> SendMatrixToMaterial =
			[](UMaterialInstanceDynamic* pMaterial, const FMatrix& Matrix, const FString& MatrixName)
			{
				pMaterial->SetVectorParameterValue(FName(MatrixName + FString("_ROW0")), FVector4(Matrix.M[0][0], Matrix.M[0][1], Matrix.M[0][2], Matrix.M[0][3]));
				pMaterial->SetVectorParameterValue(FName(MatrixName + FString("_ROW1")), FVector4(Matrix.M[1][0], Matrix.M[1][1], Matrix.M[1][2], Matrix.M[1][3]));
				pMaterial->SetVectorParameterValue(FName(MatrixName + FString("_ROW2")), FVector4(Matrix.M[2][0], Matrix.M[2][1], Matrix.M[2][2], Matrix.M[2][3]));
				pMaterial->SetVectorParameterValue(FName(MatrixName + FString("_ROW3")), FVector4(Matrix.M[3][0], Matrix.M[3][1], Matrix.M[3][2], Matrix.M[3][3]));
			};

		FMatrix H32 = Homography;		SendMatrixToMaterial(this->m_pPortalMaterialDynamic, H32, TEXT("H32"));
		FMatrix H42 = H32 * Homography; SendMatrixToMaterial(this->m_pPortalMaterialDynamic, H42, TEXT("H42"));
		FMatrix H52 = H42 * Homography; SendMatrixToMaterial(this->m_pPortalMaterialDynamic, H52, TEXT("H52"));
	}

	// Queue Render Requests : 2 Scene Captures + 2 Portal Captures
	{
		this->m_pPortalCamera_AllowOverwrite->TextureTarget = this->m_pPortalRenderTarget_AllowOverwrite_Depth2;
		this->m_pPortalCamera_AllowOverwrite->SetWorldTransform(CameraTransformArray[2]);
		this->m_pPortalCamera_AllowOverwrite->CaptureScene();

		this->m_pPortalCamera_AllowOverwrite->TextureTarget = this->m_pPortalRenderTarget_AllowOverwrite_Depth1;
		this->m_pPortalCamera_AllowOverwrite->SetWorldTransform(CameraTransformArray[1]);
		this->m_pPortalCamera_AllowOverwrite->CaptureScene();

		this->m_pPortalCamera_Scene_Depth2->SetWorldTransform(CameraTransformArray[2]);
		this->m_pPortalCamera_Scene_Depth2->CaptureScene();

		this->m_pPortalCamera_Scene_Depth1->SetWorldTransform(CameraTransformArray[1]);
		this->m_pPortalCamera_Scene_Depth1->CaptureScene();
	}

	return;
}

void APortal::synchronizeClones()
{
	if (this->m_OverlappingActors.IsEmpty()) return;

	for (AActor* pActor : this->m_OverlappingActors)
	{
		if (!IsValid(pActor) || !APortal::CloneMap.Contains(pActor)) continue;
		
		AActor* pClone = APortal::CloneMap.Find(pActor)->Get();
		
		if (!IsValid(pClone) || pClone->IsHidden()) continue;

		FTransform OppositeTransform = PortalProjectUtility::GetOppositeTransform(
			pActor->GetActorTransform(),
			this->GetActorTransform(),
			this->GetLinkedPortal()->GetActorTransform()
		);

		pClone->SetActorTransform(OppositeTransform);
	}

	return;
}

void APortal::teleportActors()
{
	// Find Actors To Teleport In This Frame
	TArray<AActor*> ActorsToTP;
	for (AActor* pActor : this->m_OverlappingActors)
	{
		if (!pActor->Implements<UPortalInteractable>()) continue;

		FVector ActorLocation = Cast<IPortalInteractable>(pActor)->GetPivotLocation();
		FVector ActorToPortal = this->GetActorLocation() - ActorLocation;

		bool bActorCrossedPortal = FVector::DotProduct(ActorToPortal, this->GetPortalNormal()) > 0.0;
		if (bActorCrossedPortal) ActorsToTP.Add(pActor);
	}

	// TP
	for (AActor* pActor : ActorsToTP)
	{
		if (!IsValid(pActor)) continue;

		Cast<IPortalInteractable>(pActor)->TeleportActor(this);
	}

	return;
}

bool APortal::isOnScreen(const FMatrix& ViewMatrix, const FMatrix& ProjectionMatrix) const
{
	FConvexVolume Frustum;
	GetViewFrustumBounds(Frustum, ViewMatrix * ProjectionMatrix, true);

	const FBoxSphereBounds Bounds = this->m_pPortalBoundary->Bounds;

	bool bIntersectBound = Frustum.IntersectBox(Bounds.Origin, Bounds.BoxExtent);
	return bIntersectBound;
}

bool APortal::isOverlapBeginValid(AActor* pActor) const
{
	bool bPortalLinked = IsValid(this->m_pLinkedPortal);
	bool bActorIsClone = pActor->Tags.Contains(FName("Clone"));

	bool bCharacterOverlapFromBehind = false;
	if (APortalProjectCharacter* pCharacter = Cast<APortalProjectCharacter>(pActor))
	{
		FVector CharacterLocation = pCharacter->GetCamera()->GetComponentLocation();
		FVector CharacterToPortal = this->GetActorLocation() - CharacterLocation;

		bCharacterOverlapFromBehind = FVector::DotProduct(this->GetPortalNormal(), CharacterToPortal) > 0.0f;
	}

	return bPortalLinked && !bActorIsClone && !bCharacterOverlapFromBehind;
}

void APortal::registerClone(AActor* pActor)
{

	AActor* pClone = APortal::CloneMap.Find(pActor)->Get();

	// Make sure clone is valid in game
	if (!IsValid(pClone))
	{
		pClone = this->createClone(pActor);
		APortal::CloneMap.Add({ pActor, pClone });
	}

	// Hide Clone (OwnerNoSee Clone ver.)
	if (pActor && pActor->IsA<APortalProjectCharacter>())
	{
		this->m_pPortalCamera_Scene_Depth1->HiddenActors.AddUnique(pClone);
	}

	// Set clone's state correct
	{
		FTransform OppositeTransform = PortalProjectUtility::GetOppositeTransform(
			pActor->GetActorTransform(),
			this->GetActorTransform(),
			this->GetLinkedPortal()->GetActorTransform()
		);

		pClone->SetActorTransform(OppositeTransform);
		pClone->SetActorHiddenInGame(false);

		pClone->AddTickPrerequisiteActor(pActor);
	}

	return;
}

void APortal::unregisterClone(AActor* pActor)
{
	AActor* pClone = APortal::CloneMap.Find(pActor)->Get();

	if (!IsValid(pClone)) return;

	pClone->SetActorHiddenInGame(true);
	pClone->SetActorLocation(FVector(-1000, -1000, -1000)); // Some Far Far Point...
	pClone->RemoveTickPrerequisiteActor(pActor);

	this->m_pPortalCamera_Scene_Depth1->HiddenActors.Remove(pClone);

	return;
}

void APortal::registerActor(AActor* pActor)
{
	if (this->m_OverlappingActors.Contains(pActor)) return;

	this->m_OverlappingActors.Add(pActor);

	return;
}

void APortal::unregisterActor(AActor* pActor)
{
	check(pActor);

	this->unregisterClone(pActor);
	this->m_OverlappingActors.Remove(pActor);

	return;
}

AActor* APortal::createClone(AActor* pActor)
{
	if (!IsValid(pActor)) return nullptr;

	FActorSpawnParameters SpawnParameters;
	{
		AActor* pTemplateActor = DuplicateObject<AActor>(pActor, pActor->GetOuter());
		pTemplateActor->Tags.Add(FName("Clone"));

		SpawnParameters.Template = pTemplateActor;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	}

	AActor* pClone = nullptr;
	{
		FTransform SpawnTransform = PortalProjectUtility::GetOppositeTransform(
			pActor->GetActorTransform(), this->GetActorTransform(),
			this->GetLinkedPortal()->GetActorTransform()
		);

		pClone = this->GetWorld()->SpawnActor<AActor>(pActor->GetClass(), SpawnTransform, SpawnParameters);
	}

	if (APortalProjectCharacter* pCharacterClone = Cast<APortalProjectCharacter>(pClone))
	{
		pCharacterClone->SetController(nullptr);
		pCharacterClone->GetMesh()->SetLeaderPoseComponent(Cast<APortalProjectCharacter>(pActor)->GetMesh());
		pCharacterClone->GetMesh()->bPauseAnims = true;

		// Portal Gun ����
		AActor* pOriginalGun = Cast<APortalProjectCharacter>(pActor)->GetPortalGun();
		AActor* pGunClone = this->createClone(pOriginalGun);
		FName WeaponSocket = pOriginalGun->GetRootComponent()->GetAttachSocketName();
		pGunClone->AttachToComponent(pCharacterClone->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocket);
	}

	if (pClone)
	{
		TInlineComponentArray<UPrimitiveComponent*> PrimitiveComponents(pClone);
		for (UPrimitiveComponent* pPrimitiveComponent : PrimitiveComponents)
		{
			if (!IsValid(pPrimitiveComponent)) continue;

			pPrimitiveComponent->SetSimulatePhysics(false);
			pPrimitiveComponent->SetGenerateOverlapEvents(true);
			pPrimitiveComponent->SetNotifyRigidBodyCollision(false);

			pPrimitiveComponent->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName, true);
			pPrimitiveComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			pPrimitiveComponent->SetCollisionResponseToAllChannels(ECR_Ignore);

			pPrimitiveComponent->RecreatePhysicsState();
		}

		pClone->SetActorTickEnabled(false);
	}

	return pClone;
}

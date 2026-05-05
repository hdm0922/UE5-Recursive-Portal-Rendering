#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "PortalInteractable.generated.h"



class APortal;

UINTERFACE(MinimalAPI)
class UPortalInteractable : public UInterface
{
	GENERATED_BODY()
};



class PORTALPROJECT_API IPortalInteractable
{
	GENERATED_BODY()

public:

	virtual void TeleportActor(APortal* pPortal);

	virtual FVector GetPivotLocation() const;

protected:

	virtual void handlePhysics(const APortal* pPortal);
};

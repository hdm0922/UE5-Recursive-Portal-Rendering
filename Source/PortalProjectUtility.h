#pragma once

#include "CoreMinimal.h"

class APortalProjectCharacter;
class UWorld;

class PORTALPROJECT_API PortalProjectUtility
{
public:

	static FVector		GetTransformedVector(const FVector& Vector, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform);
	static FVector		GetTransformedLocation(const FVector& Vector, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform);
	static FQuat		GetTransformedQuat(const FQuat& Rotation, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform);
	static FTransform	GetOppositeTransform(const FTransform& OriginTransform, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform);

	static FMatrix		GetRotationMatrix(const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform);

	static APortalProjectCharacter* GetPlayerCharacter(UWorld* pWorld, int32 PlayerIndex = 0);
	static float GetSmoothValue(float CurrentValue, float DestinationValue, float DeltaTime, float Speed);

	static bool ComputeNormalizationMatrix3x3(const TArray<FVector2D>& SourcePoints, FMatrix& OutMatrix);
	static FMatrix ComputeHomography3x3(const TArray<FVector2D>& SourcePoints, const TArray<FVector2D>& DestPoints);
	static FMatrix ComputeHomography3x3(const FVector2D* SourcePoints, const FVector2D* DestPoints);

	static FVector2D ClipToScreenUV(const FVector4& ClipPosition);
};

#include "PortalProjectUtility.h"
#include "PortalProjectCharacter.h"

#include "Kismet/GameplayStatics.h"



FVector PortalProjectUtility::GetTransformedVector(const FVector& Vector, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform)
{
    FMatrix RotationMatrix = PortalProjectUtility::GetRotationMatrix(SourcePortalTransform, TargetPortalTransform);
    return RotationMatrix.Rotator().RotateVector(Vector);
}

FVector PortalProjectUtility::GetTransformedLocation(const FVector& Vector, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform)
{
    FVector OriginToSource = SourcePortalTransform.GetLocation() - Vector;
    FVector OppositeToTarget = PortalProjectUtility::GetTransformedVector(OriginToSource, SourcePortalTransform, TargetPortalTransform);

    return TargetPortalTransform.GetLocation() - OppositeToTarget;

}

FQuat PortalProjectUtility::GetTransformedQuat(const FQuat& Rotation, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform)
{
    FMatrix RotationMatrix = PortalProjectUtility::GetRotationMatrix(SourcePortalTransform, TargetPortalTransform);
    return RotationMatrix.ToQuat() * Rotation;

}

FTransform PortalProjectUtility::GetOppositeTransform(const FTransform& OriginTransform, const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform)
{
    FVector OppositeLocation = PortalProjectUtility::GetTransformedLocation(OriginTransform.GetLocation(), SourcePortalTransform, TargetPortalTransform);
    FQuat	OppositeRotation = PortalProjectUtility::GetTransformedQuat(OriginTransform.GetRotation(), SourcePortalTransform, TargetPortalTransform);

    return FTransform(OppositeRotation, OppositeLocation, OriginTransform.GetScale3D());

}

FMatrix PortalProjectUtility::GetRotationMatrix(const FTransform& SourcePortalTransform, const FTransform& TargetPortalTransform)
{
    FVector RotationAxis = SourcePortalTransform.GetRotation().RotateVector(FVector(1.0f, 0.0f, 0.0f));

    FQuat Rotation_Flipped = FQuat(RotationAxis, UE_PI);
    FQuat Rotation_Source = SourcePortalTransform.GetRotation();
    FQuat Rotation_Target = TargetPortalTransform.GetRotation();

    return (Rotation_Target * Rotation_Source.Inverse() * Rotation_Flipped).ToMatrix();
}

APortalProjectCharacter* PortalProjectUtility::GetPlayerCharacter(UWorld* pWorld, int32 PlayerIndex)
{
    APlayerController* pPlayerController = UGameplayStatics::GetPlayerController(pWorld, PlayerIndex);
    return Cast<APortalProjectCharacter>(pPlayerController->GetCharacter());
}

float PortalProjectUtility::GetSmoothValue(float CurrentValue, float DestinationValue, float DeltaTime, float Speed)
{
    float NewValue = 0.0f;

    if (CurrentValue < DestinationValue)
    {
        NewValue = CurrentValue + DeltaTime * Speed;
        NewValue = FMath::Min(NewValue, DestinationValue);
    }
    else
    {
        NewValue = CurrentValue - DeltaTime * Speed;
        NewValue = FMath::Max(NewValue, DestinationValue);
    }

    return NewValue;
}

bool PortalProjectUtility::ComputeNormalizationMatrix3x3(const TArray<FVector2D>& SourcePoints, FMatrix& OutMatrix)
{
    if (SourcePoints.Num() == 0) return false;

    OutMatrix = FMatrix::Identity;

    FVector2D Centroid = FVector2D::Zero();
    double ScaleFactor = 0.0;

    // Compute Centroid
    {
        for (const FVector2D& Point : SourcePoints) Centroid += Point;
        Centroid /= SourcePoints.Num();
    }

    // Compute Scale Factor
    {
        double AverageDistance = 0.0;

        for (const FVector2D& Point : SourcePoints) AverageDistance += FVector2D::Distance(Point, Centroid);
        AverageDistance /= SourcePoints.Num();

        ScaleFactor = DOUBLE_UE_SQRT_2 / AverageDistance;
    }

    OutMatrix.M[0][0] = ScaleFactor;    OutMatrix.M[0][1] = 0.0;            OutMatrix.M[0][2] = -ScaleFactor * Centroid.X;
    OutMatrix.M[1][0] = 0.0;            OutMatrix.M[1][1] = ScaleFactor;    OutMatrix.M[1][2] = -ScaleFactor * Centroid.Y;
    OutMatrix.M[2][0] = 0.0;            OutMatrix.M[2][1] = 0.0;            OutMatrix.M[2][2] = 1.0;

    return true;
}

FMatrix PortalProjectUtility::ComputeHomography3x3(const TArray<FVector2D>& SourcePoints, const TArray<FVector2D>& DestPoints)
{
    const double eps = 1e-15;

    TArray<FVector2D> S_hat; S_hat.SetNum(SourcePoints.Num(), EAllowShrinking::No);
    TArray<FVector2D> D_hat; D_hat.SetNum(DestPoints.Num(), EAllowShrinking::No);

    FMatrix T_s = FMatrix::Identity; PortalProjectUtility::ComputeNormalizationMatrix3x3(SourcePoints, T_s);
    FMatrix T_d = FMatrix::Identity; PortalProjectUtility::ComputeNormalizationMatrix3x3(SourcePoints, T_d);

    // Generate S_hat, D_hat
    {
        for (int iter = 0; iter < SourcePoints.Num(); iter++)
        {
            S_hat[iter].X = (T_s.M[0][0] * SourcePoints[iter].X) + (T_s.M[0][1] * SourcePoints[iter].Y) + T_s.M[0][2];
            S_hat[iter].Y = (T_s.M[1][0] * SourcePoints[iter].X) + (T_s.M[1][1] * SourcePoints[iter].Y) + T_s.M[1][2];
        }

        for (int iter = 0; iter < DestPoints.Num(); iter++)
        {
            D_hat[iter].X = (T_d.M[0][0] * DestPoints[iter].X) + (T_d.M[0][1] * DestPoints[iter].Y) + T_d.M[0][2];
            D_hat[iter].Y = (T_d.M[1][0] * DestPoints[iter].X) + (T_d.M[1][1] * DestPoints[iter].Y) + T_d.M[1][2];
        }
    }


    double A[8][8] =
    {
        S_hat[0].X, S_hat[0].Y, 1, 0, 0, 0, -(D_hat[0].X * S_hat[0].X), -(D_hat[0].X * S_hat[0].Y),
        S_hat[1].X, S_hat[1].Y, 1, 0, 0, 0, -(D_hat[1].X * S_hat[1].X), -(D_hat[1].X * S_hat[1].Y),
        S_hat[2].X, S_hat[2].Y, 1, 0, 0, 0, -(D_hat[2].X * S_hat[2].X), -(D_hat[2].X * S_hat[2].Y),
        S_hat[3].X, S_hat[3].Y, 1, 0, 0, 0, -(D_hat[3].X * S_hat[3].X), -(D_hat[3].X * S_hat[3].Y),

        0, 0, 0, S_hat[0].X, S_hat[0].Y, 1, -(D_hat[0].Y * S_hat[0].X), -(D_hat[0].Y * S_hat[0].Y),
        0, 0, 0, S_hat[1].X, S_hat[1].Y, 1, -(D_hat[1].Y * S_hat[1].X), -(D_hat[1].Y * S_hat[1].Y),
        0, 0, 0, S_hat[2].X, S_hat[2].Y, 1, -(D_hat[2].Y * S_hat[2].X), -(D_hat[2].Y * S_hat[2].Y),
        0, 0, 0, S_hat[3].X, S_hat[3].Y, 1, -(D_hat[3].Y * S_hat[3].X), -(D_hat[3].Y * S_hat[3].Y),
    };

    double b[8] =
    {
        D_hat[0].X, D_hat[1].X, D_hat[2].X, D_hat[3].X, D_hat[0].Y, D_hat[1].Y, D_hat[2].Y, D_hat[3].Y
    };

    double X[8] = {};

    // Make [ A | b ] upper-triangular matrix
    for (int row = 0; row < 8; row++)
    {
        // Check if A[row][row] == 0
        if (FMath::Abs(A[row][row]) < eps)
        {
            // Find valid row, then swap each other
            for (int otherRow = row + 1; otherRow < 8; otherRow++)
            {
                if (FMath::Abs(A[otherRow][otherRow]) < eps) continue;

                for (int col = row; col < 8; col++) { Swap(A[row][col], A[otherRow][col]); }
                Swap(b[row], b[otherRow]);

                break;
            }
        }

        // Scale current row to make A[row][row] = 1
        {
            double divFactor = A[row][row];

            for (int col = row; col < 8; col++) { A[row][col] /= divFactor; }
            b[row] /= divFactor;
        }

        // Subract rows by A[row] to make A[otherRow][row] = 0
        for (int otherRow = row + 1; otherRow < 8; otherRow++)
        {
            double multFactor = A[otherRow][row];

            for (int col = row; col < 8; col++) { A[otherRow][col] -= multFactor * A[row][col]; }
            b[otherRow] -= multFactor * b[row];
        }
    }

    // Write proper solutions at X
    for (int row = 7; row >= 0; row--)
    {
        X[row] = b[row];
        for (int col = row + 1; col < 8; col++) { X[row] -= A[row][col] * X[col]; }
    }

    // Pack Homography Matrix (Using H[2][2] = 1.0)
    FMatrix H_hat = FMatrix::Identity;

    H_hat.M[0][0] = X[0]; H_hat.M[0][1] = X[1]; H_hat.M[0][2] = X[2];
    H_hat.M[1][0] = X[3]; H_hat.M[1][1] = X[4]; H_hat.M[1][2] = X[5];
    H_hat.M[2][0] = X[6]; H_hat.M[2][1] = X[7]; H_hat.M[2][2] = 1.0;

    FMatrix Homography = T_d.Inverse() * H_hat * T_s;

    for (int i = 0; i < 3; i++) { for (int j = 0; j < 3; j++) { Homography.M[i][j] /= Homography.M[2][2]; } }

    return Homography;
}

FMatrix PortalProjectUtility::ComputeHomography3x3(const FVector2D* SourcePoints, const FVector2D* DestPoints)
{
    TArray<FVector2D> SourcePointsArray; SourcePointsArray.SetNum(4, EAllowShrinking::No);
    TArray<FVector2D> DestPointsArray; DestPointsArray.SetNum(4, EAllowShrinking::No);

    SourcePointsArray[0] = SourcePoints[0];
    SourcePointsArray[1] = SourcePoints[1];
    SourcePointsArray[2] = SourcePoints[2];
    SourcePointsArray[3] = SourcePoints[3];

    DestPointsArray[0] = DestPoints[0];
    DestPointsArray[1] = DestPoints[1];
    DestPointsArray[2] = DestPoints[2];
    DestPointsArray[3] = DestPoints[3];

    return PortalProjectUtility::ComputeHomography3x3(SourcePointsArray, DestPointsArray);
}

FVector2D PortalProjectUtility::ClipToScreenUV(const FVector4& ClipPosition)
{
    FVector2D NDC = FVector2D(ClipPosition.X, ClipPosition.Y) / ClipPosition.W;
    return FVector2D(1.0f + NDC.X, 1.0f - NDC.Y) * 0.5f;
}
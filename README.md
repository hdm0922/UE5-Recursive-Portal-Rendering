# Recursive Portal Rendering

Unreal Engine 5 기반 재귀 Portal 렌더링 프로토타입의 핵심 구현 코드이다.

이 저장소는 전체 UE 프로젝트가 아니라, 포트폴리오 검토를 위해 선별한 주요 C++ 소스 파일만 포함한다. 전체 프로젝트는 엔진 생성 파일, 에셋, 빌드 산출물 용량 문제로 포함하지 않았다.

## Summary

| 항목 | 내용 |
| --- | --- |
| 프로젝트 | Recursive Portal Rendering |
| 주제 | Portal 2의 재귀 Portal 렌더링 모작 |
| 개발 기간 | 2025.06 ~ 2025.07 |
| 개발 인원 | 1명 |
| 엔진 | Unreal Engine 5 |
| 목표 | Scene Capture 비용을 줄이면서 깊이 5단계의 재귀 Portal 표현 |

## Problem

기본 Portal 렌더링은 `SceneCaptureComponent2D`로 연결된 Portal 반대편 장면을 `Render Target`에 렌더링한 뒤, 해당 텍스처를 Portal 표면 머티리얼에서 샘플링하는 방식으로 구현할 수 있다.

하지만 Portal 내부에 다시 Portal이 비치는 재귀적 상황에서 1회의 `Scene Capture`만으로는 더 깊은 재귀 영역의 색상 정보를 얻을 수 없기 때문에, 해당 영역이 검정색으로 출력된다.

가장 정확한 방법은 재귀 깊이만큼 `Scene Capture`를 수행하는 것이지만, `Scene Capture`는 장면을 다시 렌더링하는 비용이 큰 작업이다. 이 프로젝트에서는 실시간 렌더링 비용을 줄이기 위해 정확도를 일부 타협하고, 이미 캡처된 `Render Target`을 재사용하는 방식으로 문제를 해결했다.

## Approach

핵심 아이디어는 다음과 같다.

1. 깊이 5단계의 재귀 Portal을 표현한다.
2. 깊이 1, 2의 Render Target을 Scene Capture로 작성한다.
3. 깊이 3 이후의 재귀 영역은 깊이 2의 Render Target을 Homography로 재투영해 근사한다.
4. 위치 기반 재사용에서 발생하는 장애물 가림 오류는 Depth Masking으로 보정한다.

## Result

테스트 환경은 다음과 같다.

| 항목 | 환경 |
| --- | --- |
| CPU | AMD Ryzen 5 5600X |
| GPU | NVIDIA GeForce GTX 1650 |
| RAM | 32 GB |
| Engine | Unreal Engine 5.6.1 |
| Resolution | 1359 x 749 |

깊이 5단계 기준 성능 비교이다.

| 방식 | 표현 깊이 | Scene Capture | Depth Capture | GPU ms | FPS |
| --- | ---: | ---: | ---: | ---: | ---: |
| No Recursion | 1 | 1 | 0 | 8.3 ms | 120 |
| Naive Recursion | 5 | 5 | 0 | 18.2 ms | 55 |
| Optimized | 5 | 2 | 2 | 9.7 ms | 103 |

Depth Masking 적용 전후의 비용은 다음과 같다.

| Stat Unit | Depth Masking X | Depth Masking O |
| --- | ---: | ---: |
| Frame | 8.47 ms | 9.83 ms |
| Game | 8.25 ms | 9.27 ms |
| GPU Time | 6.67 ms | 8.44 ms |
| Draw | 249 | 267 |
| Prims | 437.8 K | 438.9 K |

## Implementation Details

### Portal Camera Transform

Portal 너머 장면이 자연스럽게 보이려면 `Player -> Portal`의 상대 관계가 `Camera -> Linked Portal`에도 동일하게 적용되어야 한다.

이를 위해 Portal 반대 방향에 Virtual Portal을 가정하고, 소스 Portal과 타겟 Portal 사이의 위치 및 회전 변환을 계산했다.

관련 코드:

- `Source/PortalProjectUtility.cpp`
  - `GetOppositeTransform`
  - `GetTransformedLocation`
  - `GetTransformedQuat`
  - `GetRotationMatrix`

### Recursive Capture

`APortal::captureSceneRecursive()`에서 매 프레임 필요한 카메라 Transform을 계산하고, 깊이별 Render Target과 머티리얼 파라미터를 갱신한다.

최종 구현에서는 깊이 1, 2에 대해서만 Color Scene Capture를 수행하고, 깊이 3 이후는 Homography 행렬을 통해 기존 Render Target을 재사용한다.

관련 코드:

- `Source/Portal.cpp`
  - `captureSceneRecursive`
  - `BeginPlay`
  - `Tick`

### Homography-Based Render Target Reuse

Portal 표면은 평면이므로, 화면에 투영된 내부 Portal 사각형과 외부 Portal 사각형 사이의 대응 관계를 Homography로 근사할 수 있다.

깊이 2 영역과 깊이 3 영역의 Screen UV 대응점을 구한 뒤 `H32`를 계산하고, 이를 누적해 `H42`, `H52`를 만들어 Material에 전달한다.

관련 코드:

- `Source/Portal.cpp`
  - `H32`, `H42`, `H52` 계산 및 Material Parameter 전달
- `Source/PortalProjectUtility.cpp`
  - `ComputeHomography3x3`
  - `ComputeNormalizationMatrix3x3`
  - `ClipToScreenUV`

### Depth Masking

Homography 기반 재사용은 픽셀의 화면 위치만으로 색상을 결정하기 때문에, Portal 내부의 재귀 영역이 장애물 뒤에 가려져야 하는 상황을 올바르게 처리하지 못할 수 있다.

이를 보정하기 위해 `SceneColorSceneDepth`로 색상과 선형 깊이를 함께 기록하고, 별도의 Depth-only Capture를 사용해 Portal 평면의 Depth를 얻었다. Material에서는 각 재귀 깊이의 후보 색상이 실제로 출력 가능한지 Depth 값을 기준으로 판단한다.

관련 코드:

- `Source/Portal.cpp`
  - `m_pPortalCamera_Scene_Depth1`
  - `m_pPortalCamera_Scene_Depth2`
  - `m_pPortalCamera_AllowOverwrite`
  - `m_pPortalRenderTarget_AllowOverwrite_Depth1`
  - `m_pPortalRenderTarget_AllowOverwrite_Depth2`

## Limitations

- 깊이 3 이후는 실제 재렌더링이 아닌 Homography 기반 재사용이므로 근사 오차가 존재한다.
- 깊이 2 Render Target의 정보가 부정확하면 더 깊은 재귀 단계의 결과도 함께 깨질 수 있다.
- Depth Capture 2회를 추가했기 때문에 완전히 비용이 없는 최적화는 아니다.
- 이 저장소는 Portal 렌더링 검토용 선별 코드이며, 전체 UE 프로젝트를 빌드할 수 있는 형태가 아니다.

## Links

- Portfolio: [Notion - Recursive Portal Rendering](https://www.notion.so/Recursive-Portal-Rendering-354aa43b4b5e80529cbbc3d1af8d57fe?source=copy_link)
- Demo: [YouTube](https://youtu.be/5NUO4_o8e14?si=igQRDWKtqIH3xl8l)

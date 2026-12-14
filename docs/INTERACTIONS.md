# 오브젝트 상호작용

[← README](../README.md) · [기본 기능 구현 사항](BASIC_FEATURES.md) · [추가 기능 구현 사항](ADVANCED_FEATURES.md) · [오브젝트 상호작용](INTERACTIONS.md)

방 안의 사물 가운데 8종은 클릭으로 동작합니다. 화면 중앙의 조준점으로 사물을 가리키면 오른쪽 위 패널에 이름 · 원제 · 해설 · 가능한 동작이 표시되고, 좌클릭하면 그 사물의 동작이 실행됩니다.

## 한눈에 보기

| 오브젝트 | 조작 | 동작 | 담당 |
|---|---|---|---|
| [토르케툼](#토르케툼) | 좌클릭 | 받침은 그대로 두고 윗부분만 회전 / 정지 | 이승언 |
| [천구의](#천구의) | `F`, 좌/우클릭 유지 | 자동 회전 켜기 · 끄기, 누르는 동안 수동 회전 | 박서현 |
| [원통 해시계](#원통-해시계) | 좌클릭 | 바늘이 다음 위치로 회전 | 박서현 |
| [사분의](#사분의) | 좌클릭 | 진자처럼 흔들림 / 정지 | 박서현 |
| [다면체 해시계](#다면체-해시계) | 좌클릭 | 다음 면이 앞으로 오도록 회전 | 박서현 |
| [책](#책) | 좌클릭 | 찬송가집 펼치기 / 덮기 | 이동헌 |
| [지구의](#지구의) | 좌클릭 | 빠르게 돌다가 서서히 멈춤 | 이동헌 |
| [컴퍼스](#컴퍼스) | 좌클릭 | 들어 올려 한 바퀴 돈 뒤 내려놓음 | 이동헌 |

## 동작 방식

1. 화면 중앙 한 픽셀로 지금 바라보는 오브젝트를 찾습니다. (거리 10 이내, [GPU ID 버퍼 피킹](ADVANCED_FEATURES.md#4-gpu-id-버퍼-피킹))
2. ImGui 패널에 해당 오브젝트의 정보와 가능한 동작을 표시합니다.
3. 좌클릭하면 `src/main.cpp`가 그 오브젝트에 구현된 동작 함수를 호출합니다.
4. 각 오브젝트는 매 프레임 자신의 애니메이션 상태를 갱신하고, 바뀐 모델 행렬로 그려집니다.

<details>
<summary>흐름도: 클릭 상호작용</summary>

```mermaid
flowchart TD
    A["조준점으로 오브젝트 가리킴"] --> B["GPU 피킹으로 오브젝트 ID 확인<br/>(거리 10 이내)"]
    B --> C["ImGui 패널에 이름 · 원제 · 해설 · 동작 표시"]
    C --> D{"좌클릭?"}
    D -->|예| E["main에서 해당 오브젝트 동작 함수 호출"]
    E --> F["오브젝트가 매 프레임 애니메이션 상태 갱신"]
    F --> G["모델 행렬 반영 후 렌더링"]
    D -->|아니오| A
```

</details>

---

## 토르케툼

<img src="images/interactions/torquetum.gif" width="640" alt="토르케툼 상호작용">

- **동작**: 클릭하면 원판 위 받침은 그대로 두고 중앙 기둥부터 윗부분만 회전합니다. 다시 클릭하면 멈춥니다.
- **구현**: 부품마다 부모 행렬을 곱해 내려가는 계층 모델 행렬에서, 중앙 기둥 단계에만 Y축 회전을 넣어 그 위 부품이 함께 돕니다. 회전 속도는 목표 속도로 조금씩 따라가게 해서 부드럽게 출발하고 멈춥니다.
- **관련 파일**: `src/objects/upper_shelf/Torquetum.cpp`

## 천구의

<img src="images/interactions/celestial.gif" width="640" alt="천구의 상호작용">

- **동작**: `F`로 자동 회전을 켜고 끕니다. 좌클릭 또는 우클릭을 누르고 있는 동안에는 서로 반대 방향으로 직접 돌릴 수 있습니다.
- **구현**: 별 지도가 그려진 구만 기울어진 축을 따라 회전하고, 받침과 고리는 고정됩니다. 회전각을 누적해 매 프레임 모델 행렬에 반영합니다.
- **관련 파일**: `src/objects/upper_shelf/CelestialGlobe.cpp`

## 원통 해시계

<img src="images/interactions/cylinder.gif" width="640" alt="원통 해시계 상호작용">

- **동작**: 클릭하면 바늘이 다음 위치로 돌아갑니다.
- **구현**: 목표 각도를 다음 위치로 바꾸고, 현재 각도가 목표 각도를 향해 보간되며 회전합니다.
- **관련 파일**: `src/objects/upper_shelf/CylinderDial.cpp`

## 사분의

<img src="images/interactions/quadrant.gif" width="640" alt="사분의 상호작용">

- **동작**: 클릭하면 매달린 추(무게추)가 진자처럼 흔들리고, 다시 클릭하면 멈춥니다.
- **구현**: 위상 φ에 2π · dt / 주기를 더해 가고, 추의 각도를 진폭 · sin(φ)로 계산합니다. 위상은 2π로 나눈 나머지로 유지해 오래 실행해도 값이 커지지 않습니다.
- **관련 파일**: `src/objects/upper_shelf/Quadrant.cpp`

## 다면체 해시계

<img src="images/interactions/sundial.gif" width="640" alt="다면체 해시계 상호작용">

- **동작**: 클릭하면 다음 면이 앞으로 오도록 돌아갑니다.
- **구현**: 목표 각도를 다음 면의 각도로 바꾸고, 현재 각도가 목표 각도를 향해 보간되며 회전합니다.
- **관련 파일**: `src/objects/upper_shelf/PolyhedralSundial.cpp`

## 책

<img src="images/interactions/books.gif" width="640" alt="책 상호작용">

- **동작**: 클릭하면 찬송가집을 펼치거나 덮습니다.
- **구현**: 펼침 각도별 페이지 모양을 [종이 시뮬레이션](ADVANCED_FEATURES.md#5-시뮬레이션-기반-배치)으로 미리 계산해 두고, 애니메이션 중에는 그 사이를 보간합니다. 실행 중에 시뮬레이션을 다시 돌리지 않아 비용이 거의 없습니다.
- **관련 파일**: `src/objects/lower_shelf/book.cpp`, `src/objects/lower_shelf/book_pose_data.h`

## 지구의

<img src="images/interactions/terrestrial.gif" width="640" alt="지구의 상호작용">

- **동작**: 클릭하면 빠르게 돌다가 점점 느려지며 멈춥니다.
- **구현**: 각속도를 ω(t) = ω0 · e^(−2t)로 지수적으로 줄이고, 그동안 도는 각도 (ω0 − ω) / 2를 더합니다. 각속도가 1°/s 아래로 내려가면 멈춥니다.
- **관련 파일**: `src/objects/lower_shelf/globe.cpp`

## 컴퍼스

<img src="images/interactions/compass.gif" width="640" alt="컴퍼스 상호작용">

- **동작**: 클릭하면 위로 들어 올려 한 바퀴 돈 뒤 다시 내려놓습니다.
- **구현**: 올라감 → 360° 회전 → 내려옴 세 구간으로 나누고, 각 구간의 진행률 t에 smootherstep(6t⁵ − 15t⁴ + 10t³)을 적용해 시작과 끝을 부드럽게 했습니다. 자세는 바늘 끝을 축으로 쿼터니언 slerp로 보간합니다.
- **관련 파일**: `src/objects/lower_shelf/compass.cpp`

---

[← README](../README.md) · [기본 기능 구현 사항](BASIC_FEATURES.md) · [추가 기능 구현 사항](ADVANCED_FEATURES.md) · [오브젝트 상호작용](INTERACTIONS.md)

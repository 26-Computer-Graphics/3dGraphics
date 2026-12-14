# 기본 기능 구현 사항

[← README](../README.md) · [기본 기능 구현 사항](BASIC_FEATURES.md) · [추가 기능 구현 사항](ADVANCED_FEATURES.md) · [오브젝트 상호작용](INTERACTIONS.md)

최종 발표의 기본 요구사항(전시 공간, 오브젝트 모델링, 재질 · 텍스처, 조명, 이동 · 충돌, UI · 상호작용) 구현을 정리했습니다. 고급 기능은 [추가 기능 구현 사항](ADVANCED_FEATURES.md)에 있습니다. 흐름도는 펼쳐서 볼 수 있습니다.

### 1. 닫힌 전시 공간

| 공간 | 사용 기술 | 관련 파일 |
|---|---|---|
| 그림 속 방 | 바닥 · 벽 · 커튼을 메시로 구성, 바닥은 프래그먼트 셰이더에서 코스마티 문양을 절차적으로 생성 + 대리석 얼룩 텍스처, 커튼은 다마스크 무늬 텍스처 | `src/scene/background.cpp`, `shaders/background_mesh_*shader.glsl` |
| 미술관 전시장 | 벽 · 바닥 · 액자 · 조명을 박스 메시로 조합 | `src/scene/Gallery.cpp`, `shaders/gallery_mesh_*shader.glsl` |

- 두 공간은 같은 월드 안에서 x = 50 떨어진 좌표에 배치하고, 이동 가능 영역을 제한해 닫힌 공간으로 만들었습니다.
- 두 공간을 액자로 잇는 방법은 추가 기능의 [스텐실 포털 + 액자 평면화](ADVANCED_FEATURES.md#3-스텐실-포털--액자-평면화)에 정리했습니다.

<details>
<summary>흐름도: 공간 구성 흐름</summary>

```mermaid
flowchart TD
    A["방 메시<br/>바닥 · 벽 · 커튼"] --> C["같은 월드 좌표계"]
    B["전시장 메시<br/>벽 · 바닥 · 액자 · 조명"] --> C
    C --> D["x = 50 떨어진 위치에 배치"]
    D --> E["이동 가능 영역 제한<br/>(닫힌 공간)"]
    E --> F["액자로 연결<br/>(추가 기능: 스텐실 포털)"]
```

</details>

### 2. 오브젝트 모델링 (14종)

공통 파이프라인: **형태 정의(수식 · 프리미티브 조합 · 거리 함수) → 정점/법선/UV 생성 → GPU 버퍼 업로드 → 모델 행렬로 배치 → 오브젝트 셰이더로 렌더링**

책 페이지 곡면과 플루트 관 배치는 시뮬레이션을 쓴 부분이라 [추가 기능 구현 사항](ADVANCED_FEATURES.md#5-시뮬레이션-기반-배치)에 정리했습니다.

| 오브젝트 | 모델링 기술 | 담당 | 관련 파일 |
|---|---|---|---|
| 탁자 | 박스 프리미티브 조합 | 이승언 | `src/scene/Table.cpp` |
| 카펫 | 격자 메시를 상판 모서리에서 원호로 굽힘(수평 R·sin(d/R), 아래 R·(1−cos(d/R))) + 처짐 · 물결 · 주름 함수, 카펫 텍스처 | 이승언 | `src/scene/Carpet.cpp` |
| 토르케툼 | 박스 · 원기둥 · 쐐기 원판(높이 H + R·tan ε) · 링 프리미티브, 부품별 계층 모델 행렬 | 이승언 | `src/objects/upper_shelf/Torquetum.cpp` |
| 스탠딩 카메라(광원) | 박스 부품으로 삼각대와 본체 구성, 광원 위치와 방향에 맞춰 배치 | 이승언 | `src/scene/StandCamera.cpp` |
| 천구의 | 구 + 링 + 받침, 별 지도 텍스처(4096×2048)를 코드로 생성(격자 · 황도 · 별자리) | 박서현 | `src/objects/upper_shelf/CelestialGlobe.cpp` |
| 원통 해시계 | 단면 곡선을 축 둘레로 회전시킨 회전체(lathe) 메시 | 박서현 | `src/objects/upper_shelf/CylinderDial.cpp` |
| 사분의 | 사분원 눈금판 + 추 | 박서현 | `src/objects/upper_shelf/Quadrant.cpp` |
| 다면체 해시계 | 잘린 피라미드 다면체, 면마다 해시계 문양 절차적 생성 | 박서현 | `src/objects/upper_shelf/PolyhedralSundial.cpp` |
| 해골 | 거리 함수(SDF)로 정의한 형태를 Surface Nets로 메시화, 주변 가림(AO) 기반 색 ([아래 설명](#해골-sdf-기반-모델링)) | 박서현 | `src/objects/skull/Skull.cpp` |
| 류트 | 회전 프로파일 + 리브 단위 몸통(타원체 법선), 베지어 곡선 튜브 현, 나무결 셰이더 | 이동헌 | `src/objects/lower_shelf/lute.cpp` |
| 책 2권 | 표지 · 책등 · 페이지 메시, 페이지 이미지 텍스처, 가죽 노멀 맵 (페이지 곡면은 [추가 기능: 시뮬레이션](ADVANCED_FEATURES.md#5-시뮬레이션-기반-배치)) | 이동헌 | `src/objects/lower_shelf/book.cpp` |
| 지구의 | UV 구 + 지도 텍스처 + 손잡이 축 | 이동헌 | `src/objects/lower_shelf/globe.cpp` |
| 플루트 케이스 | 원기둥 관 메시, 구멍은 프래그먼트 셰이더에서 discard (관 배치는 [추가 기능: GJK](ADVANCED_FEATURES.md#5-시뮬레이션-기반-배치)) | 이동헌 | `src/objects/lower_shelf/pipe_bundle.cpp` |
| 컴퍼스 | 회전체 부품 조합 | 이동헌 | `src/objects/lower_shelf/compass.cpp` |

<details>
<summary>흐름도: 오브젝트 생성 · 렌더링 흐름</summary>

```mermaid
flowchart TD
    A["형태 정의<br/>수식 · 프리미티브 조합 · SDF"] --> B["정점 · 법선 · UV 생성<br/>(CPU)"]
    B --> C["GPU 버퍼 업로드<br/>VAO / VBO / EBO"]
    C --> D["모델 행렬로 배치<br/>(계층 행렬 포함)"]
    D --> E["오브젝트 셰이더 렌더링"]
    E --> F["화면"]
```

</details>

#### 해골: SDF 기반 모델링

해골은 곡면이 복잡해 정점을 직접 찍는 대신, 거리 함수로 모양을 정의한 뒤 메시로 변환했습니다.

- **파이프라인**
  1. 두개골 · 얼굴 · 턱 등을 타원체 · 캡슐 거리 함수로 정의
  2. smin(a, b) = min(a, b) − h²k/4 (h = max(k − |a − b|, 0)/k)로 부드럽게 합성, smax로 눈구멍 · 콧구멍 제거
  3. 3D 격자에서 부호가 바뀌는 칸마다 정점 하나(모서리 교차점 평균) 배치 → Surface Nets로 사각형 연결
  4. 주변 가림(AO) 값으로 움푹한 곳을 어둡게 색칠
- **관련 파일**: `src/objects/skull/Skull.cpp`

<details>
<summary>흐름도: SDF 메시화 파이프라인</summary>

```mermaid
flowchart TD
    A["타원체 · 캡슐<br/>거리 함수"] --> B["smooth min 합성<br/>smax로 구멍 제거"]
    B --> C["3D 격자 샘플링"]
    C --> D["부호가 바뀌는 칸마다<br/>정점 1개 (교차점 평균)"]
    D --> E["Surface Nets<br/>사각형 연결"]
    E --> F["AO 기반 색"]
    F --> G["해골 메시"]
```

</details>

### 3. 재질 및 텍스처

| 종류 | 적용 대상 | 방식 |
|---|---|---|
| 이미지 텍스처 | 카펫, 바닥 대리석 얼룩, 커튼 무늬, 책 페이지, 지구의 지도 | stb_image로 로드 → `glTexImage2D` → 셰이더에서 UV 샘플링 |
| 절차적 텍스처 | 천구의 별 지도, 다면체 해시계 문양 | CPU에서 픽셀 계산 후 텍스처 생성 |
| 절차적 셰이더 | 코스마티 바닥 문양, 류트 나무결 | 프래그먼트 셰이더에서 위치 좌표로 직접 계산 |
| 노멀 맵 | 책 가죽 표지 | 코드로 만든 노멀 맵으로 가죽 결 표현 ([아래 설명](#책-가죽-노멀-맵)) |
| 재질 파라미터 | 전체 | 오브젝트 · 부품별 색 · 반사 강도 · shininess를 uniform으로 지정 |

<details>
<summary>흐름도: 텍스처 · 재질 흐름</summary>

```mermaid
flowchart TD
    subgraph IMG["이미지 텍스처"]
        A1["PNG / JPG"] --> A2["stb_image 로드"] --> A3["glTexImage2D<br/>밉맵 생성"]
    end
    subgraph PROC["절차적 텍스처"]
        B1["CPU에서 픽셀 계산<br/>별 지도 · 해시계 문양 · 노멀 맵"] --> B2["glTexImage2D"]
    end
    subgraph SH["셰이더 계산"]
        C1["프래그먼트 셰이더에서<br/>위치로 직접 계산<br/>바닥 문양 · 나무결"]
    end
    A3 --> S["UV 샘플링"]
    B2 --> S
    S --> M["재질 색 · 반사 파라미터"]
    C1 --> M
    M --> L["조명 계산"]
```

</details>

#### 책 가죽 노멀 맵

- **목적**: 책 가죽 표지에 오돌토돌한 결을 메시를 늘리지 않고 표현
- **파이프라인**
  1. 셀룰러 노이즈(Worley 방식)로 가죽 표면의 높이 맵을 만듭니다.
  2. 이웃 픽셀과의 높이 차이로 각 픽셀의 노멀을 계산해 텍스처의 R · G 채널에 저장합니다. (B는 높이, A는 얼룩무늬)
  3. 프래그먼트 셰이더에서 `dFdx` · `dFdy`(화면에서 이웃 픽셀 사이의 위치 · UV 변화량)로 표면의 탄젠트 방향을 구합니다. 정점마다 탄젠트를 미리 계산해 넘기지 않아도 됩니다.
  4. 이 탄젠트 방향을 기준으로 표면 노멀을 기울여, 빛을 받을 때 가죽 결이 울퉁불퉁하게 보이게 합니다.
- **관련 파일**: `src/objects/lower_shelf/book.cpp`, `shaders/book_mesh_fshader.glsl`

<details>
<summary>흐름도: 노멀 맵 파이프라인</summary>

```mermaid
flowchart TD
    A["셀룰러 노이즈<br/>높이 맵"] --> B["이웃 높이 차이로<br/>노멀 계산"]
    B --> C["RG = 노멀, B = 높이<br/>A = 얼룩 텍스처"]
    C --> D["프래그먼트 셰이더 샘플링"]
    D --> E["dFdx / dFdy로<br/>탄젠트 · 바이탄젠트"]
    E --> F["노멀 기울이기"]
    F --> G["조명 계산"]
```

</details>

### 4. 조명

- **광원**: 장면 정면의 스탠딩 카메라 위치에 점광원 + 스포트라이트 방향 설정
- **Blinn-Phong**: H = normalize(L + V), 반사광 = ks · max(N·H, 0)^shininess, 확산광 = kd · max(N·L, 0)
- **스포트라이트 감쇠**: spot = clamp((dot(−L, lightDir) − cosOuter) / (cosInner − cosOuter), 0, 1)
- 모든 오브젝트 셰이더가 같은 조명 uniform을 사용하도록 `ShaderManager`에서 일괄 설정
- 그림자는 추가 기능의 [큐브맵 전방향 그림자](ADVANCED_FEATURES.md#1-큐브맵-전방향-그림자--pcf)에 정리했습니다.

<details>
<summary>흐름도: 조명 계산 흐름</summary>

```mermaid
flowchart TD
    A["N, L, V 계산"] --> B["확산광<br/>kd · max(N·L, 0)"]
    A --> C["하프 벡터 H = normalize(L + V)<br/>반사광 ks · max(N·H, 0)^s"]
    B --> D["합산"]
    C --> D
    D --> E["스포트라이트 감쇠<br/>(cosOuter ~ cosInner)"]
    E --> F["그림자 비율 곱하기<br/>(추가 기능: 큐브맵 그림자)"]
    F --> G["+ 환경광 → 최종 색"]
```

</details>

### 5. 상호작용 · 네비게이션 · UI

| 구성 | 사용 기술 | 관련 파일 |
|---|---|---|
| 1인칭 카메라 | 마우스 이동량 × 감도로 yaw/pitch 누적(pitch ±85° 제한), `glm::lookAt`으로 뷰 행렬, `GLFW_CURSOR_DISABLED` | `src/main.cpp` |
| 이동 | WASD, yaw만 사용한 수평 이동, 속도 × dt, Ctrl 앉기(눈높이 보간) | `src/main.cpp` |
| 충돌 | 바닥 평면 AABB 히트박스(탁자 · 해골 · 광원 받침) + 플레이어 반지름 0.4 확장, 걸을 수 있는 영역 사각형, x/z 축 분리 검사로 미끄러짐, 액자 모서리 별도 판정 | `src/main.cpp` |
| 해설 UI | Dear ImGui 패널(이름 · 원제 · 해설 · 가능한 동작), 맑은 고딕 폰트 | `src/main.cpp` |
| 클릭 상호작용 | 바라보는 오브젝트의 동작 함수를 main에서 호출 (오브젝트 판별은 [추가 기능: GPU ID 버퍼 피킹](ADVANCED_FEATURES.md#4-gpu-id-버퍼-피킹)) | 각 오브젝트 + `src/main.cpp` |

오브젝트별 상호작용과 예시 영상은 [오브젝트 상호작용](INTERACTIONS.md) 문서에 정리했습니다.

<details>
<summary>흐름도: 입력 → 이동 → 상호작용 흐름</summary>

```mermaid
flowchart TD
    A["키보드 · 마우스 입력"] --> B["마우스 이동량 × 감도<br/>yaw / pitch 누적, pitch ±85° 제한"]
    A --> C["WASD 이동량<br/>yaw 기준 수평 방향 × 속도 × dt"]
    B --> D["glm::lookAt 뷰 행렬"]
    C --> E{"x축 이동 후<br/>영역 · 히트박스 검사"}
    E -->|통과| F["x 반영"]
    E -->|막힘| G["x 무시"]
    F --> H{"z축 이동 후<br/>영역 · 히트박스 · 액자 모서리 검사"}
    G --> H
    H -->|통과| I["z 반영"]
    H -->|막힘| J["z 무시 → 벽 따라 미끄러짐"]
    I --> K["액자 통과 시 공간 좌표 이동"]
    J --> K
    K --> L["바라보는 오브젝트 확인<br/>(추가 기능: GPU 피킹)"]
    L --> M["ImGui 패널에 이름 · 원제 · 해설 · 동작 표시"]
    M --> N{"좌클릭?"}
    N -->|예| O["main에서 해당 오브젝트 동작 함수 호출"]
```

</details>

---

[← README](../README.md) · [기본 기능 구현 사항](BASIC_FEATURES.md) · [추가 기능 구현 사항](ADVANCED_FEATURES.md) · [오브젝트 상호작용](INTERACTIONS.md)

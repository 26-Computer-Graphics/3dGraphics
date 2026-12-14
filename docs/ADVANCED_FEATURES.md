# 추가 기능 구현 사항

[← README](../README.md) · [기본 기능 구현 사항](BASIC_FEATURES.md) · [추가 기능 구현 사항](ADVANCED_FEATURES.md)

각 기능별로 구현 이유, 단계(파이프라인), 수식, 관련 파일을 정리했습니다. 흐름도는 펼쳐서 볼 수 있습니다.

### 1. 큐브맵 전방향 그림자 + PCF

- **이유**: 점광원은 사방으로 빛을 내므로 한 방향 그림자 맵으로는 부족
- **파이프라인**
  1. `GL_DEPTH_COMPONENT24` 큐브맵 텍스처를 프레임버퍼에 연결
  2. 광원 위치에서 6방향 뷰 행렬, FOV 90° · 종횡비 1 투영으로 6번 렌더링
  3. 깊이 셰이더에서 (광원까지 거리 / far)를 저장
  4. 메인 패스에서 current = |frag − light|, closest = texture(shadowCube, frag − light).r · far
  5. current − bias > closest 이면 그림자 (bias 0.03으로 shadow acne 방지)
  6. PCF: 20개 오프셋 방향, 반경 (1 + 시점 거리 / far) / 40 으로 샘플링해 평균
- **관련 파일**: `src/rendering/ShadowMap.cpp`, `shaders/shadow_depth_*shader.glsl`, 각 오브젝트 프래그먼트 셰이더

<details>
<summary>흐름도: 그림자 파이프라인</summary>

```mermaid
flowchart TD
    subgraph P1["그림자 패스"]
        A["깊이 큐브맵 FBO<br/>GL_DEPTH_COMPONENT24"] --> B["광원 위치에서 6방향<br/>FOV 90° · 종횡비 1"]
        B --> C["각 면에 거리 / far 저장"]
    end
    subgraph P2["메인 패스"]
        D["current = |frag − light|"] --> E["closest = 큐브맵 샘플 × far"]
        E --> F{"current − bias > closest?"}
        F -->|예| G["그림자"]
        F -->|아니오| H["빛 받음"]
        G --> I["PCF: 20방향 반복 후 평균"]
        H --> I
        I --> J["조명에 그림자 비율 적용"]
    end
    C --> D
```

</details>

### 2. 액자 평면화 (3D 공간을 그림처럼 보이게)

- **파이프라인 (정점 셰이더)**
  1. 기준 시점 E: 액자 앞 3.0, 서 있는 눈높이
  2. 정점 P에 대해 d = P − E, 액자 평면 n·x + w = 0과의 교점 t = −(n·E + w) / (n·d)
  3. Q = E + d̂ · (|d|t + 0.04 · (|d| − |d|t)) → 깊이 4%만 남겨 Z-fighting 방지
  4. 최종 위치 = mix(P, Q, flatten)
- **전환 조건**: 액자 정면 거리 · 옆 위치로 목표값 결정, 실제 값은 초당 1.2로 따라가 부드럽게 전환
- **관련 파일**: 각 오브젝트 정점 셰이더, `src/main.cpp`

<details>
<summary>흐름도: 액자 평면화 파이프라인</summary>

```mermaid
flowchart TD
    A["정점 P<br/>(월드 좌표)"] --> B["d = P − E<br/>E: 액자 앞 3.0, 선 눈높이"]
    B --> C["평면과 교점<br/>t = −(n·E + w) / (n·d)"]
    C --> D["Q = E + d̂ · (|d|t + 0.04 · (|d| − |d|t))<br/>깊이 4% 유지"]
    D --> E["mix(P, Q, flatten)"]
    E --> F["뷰 · 투영 → 화면"]
    G["플레이어 위치<br/>정면 거리 · 옆 위치"] --> H["목표 flatten 값"]
    H --> I["초당 1.2로 따라감"]
    I --> E
```

</details>

### 3. 스텐실 포털 (두 공간 연결)

- **파이프라인**
  1. 현재 공간을 평소대로 렌더링
  2. 액자 구멍 사각형을 `glStencilFunc(GL_ALWAYS, 1)`, `GL_REPLACE`로 그려 스텐실 1 기록 (색 · 깊이 쓰기 끔)
  3. 다른 공간을 `glStencilFunc(GL_EQUAL, 1)`로 렌더링 → 구멍 픽셀에만 보임
  4. `gl_ClipDistance[0]`로 액자 평면보다 관람객 쪽 물체 제거
  5. 액자 0.5 이내에서는 두 공간을 잇는 터널 메시로 전환 (근평면 문제 방지)
  6. 플레이어가 액자를 통과하면 다른 공간 좌표로 위치 이동
- **관련 파일**: `src/scene/Gallery.cpp`, `src/main.cpp`

<details>
<summary>흐름도: 스텐실 포털 파이프라인</summary>

```mermaid
flowchart TD
    S["매 프레임 메인 패스"] --> G{"플레이어가<br/>액자 0.5 이내?"}
    G -->|예| H["두 공간을 잇는<br/>터널 메시로 렌더링"]
    G -->|아니오| A["현재 공간 렌더링"]
    A --> B["액자 구멍 사각형 렌더링<br/>GL_ALWAYS, 1 · GL_REPLACE<br/>색 · 깊이 쓰기 끔"]
    B --> C["스텐실 버퍼: 구멍 픽셀 = 1"]
    C --> D["다른 공간 렌더링<br/>GL_EQUAL, 1"]
    D --> E["gl_ClipDistance로<br/>액자 앞쪽 물체 제거"]
    E --> F["구멍 안에만 다른 공간이 보임"]
    H --> I{"액자를 통과했나?"}
    F --> I
    I -->|예| J["다른 공간 좌표로<br/>플레이어 위치 이동"]
    I -->|아니오| K["다음 프레임"]
    J --> K
```

</details>

### 4. 해골 왜상 (anamorphosis) 정점 셰이더

- **파이프라인 (정점 셰이더)**
  1. 비밀 시점 E: 해골에서 정해진 방향으로 4.0 떨어진 앉은 눈높이
  2. 정점 P를 지나는 광선과 바닥 평면의 교점 t = (planeY − E.y) / (P − E).y
  3. lift = spread · max(farDist − |P − E|, 0)
  4. Q = E + (P − E)·t − normalize(P − E)·lift → 광선 방향으로만 당겨 깊이 순서 보존
  5. 최종 위치 = mix(P, Q, anamorphAmount)
- **원리**: P와 Q가 E에서 출발한 같은 광선 위에 있어 E에서는 원래 해골, 다른 곳에서는 바닥에 늘어진 형체로 보임
- **각도 전환**: 해골 기준 관람 방향각 θ = atan2를 계산, 원작 시점 범위(−25° ~ 120°)를 벗어난 정도에 smoothstep(−15°, 45°)을 적용해 실제 3D 해골로 점진 복원. 액자 속 그림 상태에서는 항상 왜상
- **관련 파일**: `src/objects/skull/AnamorphSkull.cpp`, `shaders/anamorph_mesh_*shader.glsl`, `src/main.cpp`

<details>
<summary>흐름도: 왜상 파이프라인</summary>

```mermaid
flowchart TD
    A["해골 정점 P"] --> B["비밀 시점 E에서 P를 지나는 광선"]
    B --> C["바닥과 교점<br/>t = (planeY − E.y) / (P − E).y"]
    C --> D["lift = spread · max(farDist − |P − E|, 0)"]
    D --> E["Q = E + (P − E)t − normalize(P − E) · lift"]
    E --> F["mix(P, Q, anamorphAmount)"]
    G["관람 방향각 θ = atan2"] --> H["원작 시점 범위<br/>−25° ~ 120° 벗어난 정도"]
    H --> I["1 − smoothstep(−15°, 45°)"]
    I --> J{"액자 속 그림 상태?"}
    J -->|예| K["amount = 1 (항상 왜상)"]
    J -->|아니오| L["amount = 계산값"]
    K --> F
    L --> F
```

</details>

### 5. GPU ID 피킹

- **파이프라인**
  1. 시저 테스트로 화면 중앙 1×1 픽셀만 활성화
  2. 각 오브젝트를 같은 정점 변형(평면화 · 왜상)을 적용한 채 ID / 255를 R 채널에 출력
  3. `glReadPixels`로 색과 깊이를 읽어 ID 복원 (0 = 없음)
  4. 깊이 선형화: 거리 = 2nf / (f + n − z_ndc(f − n)), n = 0.1, f = 60 → 10 이내만 선택
  5. 선택된 오브젝트를 UI 패널에 표시, 좌클릭 시 동작 함수 호출
- **장점**: 셰이더에서 모양이 바뀌는 물체도 화면에 보이는 그대로 선택
- **관련 파일**: `shaders/pick_*shader.glsl`, `src/main.cpp`

<details>
<summary>흐름도: 피킹 파이프라인</summary>

```mermaid
flowchart TD
    A["시저 테스트<br/>화면 중앙 1×1"] --> B["오브젝트별 ID / 255를<br/>R 채널로 렌더링<br/>(평면화 · 왜상 동일 적용)"]
    B --> C["glReadPixels<br/>색 · 깊이"]
    C --> D["깊이 선형화<br/>2nf / (f + n − z(f − n))"]
    D --> E{"거리 ≤ 10?"}
    E -->|예| F["hoveredObject = ID"]
    E -->|아니오| G["선택 없음"]
    F --> H["UI 패널 표시"]
    H --> I["좌클릭 → 동작 함수 호출"]
```

</details>

### 6. 시뮬레이션 기반 배치

| 대상 | 기술 | 파이프라인 |
|---|---|---|
| 책 페이지 | 위치 기반 제약 반복 | 종이를 점 사슬로 모델링 → 길이 보존 · 굽힘 저항(p[i−1] − 2p[i] + p[i+1] 감소) · 층 분리 제약 반복 → 펼침 각도별 포즈 bake → 애니메이션 시 보간 |
| 커튼 | XPBD 천 시뮬레이션 | 입자 격자 → 거리 제약 Δλ = (L − d − α̃λ) / (w + α̃), α̃ = compliance / Δt² → 주름 안정화 후 메시로 사용 |
| 플루트 관 | GJK 충돌 판정 | 관을 위에서 내리며 GJK(support 함수 · 심플렉스 축소)로 충돌 검사 → 첫 충돌 구간에서 이진 탐색으로 정지 높이 결정 |

<details>
<summary>흐름도: 시뮬레이션 파이프라인</summary>

```mermaid
flowchart TD
    subgraph BOOK["책 페이지 (종이 시뮬레이션)"]
        direction TB
        B1["종이 = 점 사슬"] --> B2["길이 보존"]
        B2 --> B3["굽힘 저항<br/>p[i−1] − 2p[i] + p[i+1] 감소"]
        B3 --> B4["층 분리"]
        B4 --> B7{"수렴?"}
        B7 -->|아니오| B2
        B7 -->|예| B5["펼침 각도별 포즈 bake"]
        B5 --> B6["애니메이션 시 보간"]
    end
    subgraph CLOTH["커튼 (XPBD 천 시뮬레이션)"]
        direction TB
        C1["입자 격자"] --> C2["XPBD 거리 제약<br/>Δλ = (L − d − α̃λ) / (w + α̃)"]
        C2 --> C4{"안정화?"}
        C4 -->|아니오| C2
        C4 -->|예| C3["주름 모양을 메시로 사용"]
    end
    subgraph PIPE["플루트 관 (GJK 배치)"]
        direction TB
        P1["관을 위에서 조금씩 내림"] --> P2{"GJK 충돌?"}
        P2 -->|아니오| P1
        P2 -->|예| P3["이진 탐색으로<br/>정지 높이 결정"]
        P3 --> P4["다음 관"]
    end
```

</details>

### 7. SDF 기반 모델링 (해골)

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

### 8. 절차적 노멀 맵 (책 가죽)

- 셀룰러 노이즈 높이 맵 → 이웃 높이 차이로 노멀 계산 → RG 채널 저장 → 셰이더에서 dFdx/dFdy로 탄젠트 · 바이탄젠트를 구해 노멀 기울임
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

<details>
<summary>착시 원리 그림</summary>

**액자 평면화**: 기준 시점 E에서 정점 P로 향하는 광선과 액자 평면의 교점으로 정점을 이동

![flatten](images/diagram_flatten.jpg)

**해골 왜상**: 비밀 시점 E에서 P를 지나는 광선을 바닥까지 연장한 점 Q로 이동. E에서는 P와 Q가 같은 위치로 보임

![anamorph](images/diagram_anamorph.jpg)

</details>

---

[← README](../README.md) · [기본 기능 구현 사항](BASIC_FEATURES.md) · [추가 기능 구현 사항](ADVANCED_FEATURES.md)

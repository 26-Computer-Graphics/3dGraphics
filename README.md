# 대사들 3D 전시관 (The Ambassadors 3D Gallery)

> 그림인 줄 알았던 장면 속으로 걸어 들어가는 전시

한스 홀바인의 「대사들」(1533) 속 사물들을 OpenGL로 직접 모델링하고, 미술관 액자 속 그림에서 3D 공간으로 걸어 들어가는 경험을 구현한 컴퓨터그래픽스 팀 프로젝트입니다.

![teaser](docs/images/teaser.jpg)

- 팀: 기우회 (박서현 · 이동헌 · 이승언)
- 과목: 2026 컴퓨터그래픽스 팀 프로젝트

---

## 목차

1. [프로젝트 소개](#프로젝트-소개)
2. [주요 기능](#주요-기능)
3. [전체 렌더링 파이프라인](#전체-렌더링-파이프라인)
4. [기본 기능 구현 사항](#기본-기능-구현-사항)
5. [추가 기능 구현 사항](#추가-기능-구현-사항)
6. [개발 환경 및 라이브러리](#개발-환경-및-라이브러리)
7. [다운로드 및 실행](#다운로드-및-실행)
8. [조작법](#조작법)
9. [프로젝트 구조](#프로젝트-구조)
10. [팀원 및 역할](#팀원-및-역할)
11. [출처 및 생성형 AI 사용 고지](#출처-및-생성형-ai-사용-고지)

---

## 프로젝트 소개

- 원작 「대사들」에서 두 인물 사이 선반에 놓인 천문 기구, 악기, 책, 지구의와 바닥의 해골 등 **사물 14종을 외부 3D 모델 없이 코드로 직접 모델링**했습니다.
- 관람객은 미술관 전시장에 걸린 **평면 그림**을 보다가, 액자 정면으로 다가가면 그림이 **3D 공간**으로 바뀌고 그대로 걸어 들어가게 됩니다.
- 원작에서 비스듬히 봐야만 보이는 **해골 왜상(anamorphosis)** 을 실제 시점 착시로 재현했습니다.
- 사물을 클릭하면 각자의 동작이 실행되고, 해설 UI에 이름 · 원제 · 설명이 표시됩니다.
- 사물 제작에 집중하기 위해 인물은 넣지 않았고, 그림에 보이지 않는 부분은 당시의 시대적 요소를 반영하고 상상으로 채웠습니다.

---

## 주요 기능

### 액자 속 그림 → 3D 공간

| 멀리서: 액자 속 평면 그림 | 가까이: 3D 공간으로 진입 |
|:---:|:---:|
| ![gallery far](docs/images/gallery_far.jpg) | ![gallery near](docs/images/gallery_near.jpg) |

### 해골 왜상

| 정면: 바닥에 늘어진 형체 | 비밀 시점(앉아서): 원래 해골 |
|:---:|:---:|
| ![skull front](docs/images/skull_front.jpg) | ![skull secret](docs/images/skull_secret.jpg) |

### 전방향 그림자

| 그림자 끔 | 그림자 켬 |
|:---:|:---:|
| ![shadow off](docs/images/shadow_off.jpg) | ![shadow on](docs/images/shadow_on.jpg) |

### 클릭 상호작용 + 해설 UI

![ui](docs/images/ui_picking.jpg)

| 오브젝트 | 상호작용 |
|---|---|
| 천구의 | F: 자동 회전 켜기/끄기, 좌/우클릭 유지: 수동 회전 |
| 원통 해시계 | 클릭 시 바늘이 다음 위치로 회전 |
| 사분의 | 클릭 시 추가 진자 운동 |
| 다면체 해시계 | 클릭 시 다음 면으로 회전 |
| 토르케툼 | 클릭 시 받침은 고정, 윗부분만 회전 |
| 책 (찬송가집) | 클릭 시 펼치기 / 덮기 |
| 지구의 | 클릭 시 회전 후 서서히 감속 정지 |
| 컴퍼스 | 클릭 시 들어 올려 한 바퀴 회전 후 내려놓음 |

---

## 전체 렌더링 파이프라인

> 파이프라인: 데이터(정점 · 텍스처 · 입력)가 화면에 그려지기까지 거치는 처리 단계의 순서입니다. 각 기능 아래에 단계 목록과 흐름도를 함께 정리했습니다.

```
[초기화]  오브젝트 init(): CPU에서 정점(위치 · 법선 · UV) 생성 → VAO/VBO/EBO 업로드 → 텍스처 생성/로드
          ShaderManager: 오브젝트별 셰이더 로드
          main: 충돌 상자 · 카메라 · 광원 설정

[매 프레임]
  1. 입력 처리      키보드 · 마우스 → 카메라 이동/회전, 충돌 검사, 포털 통과 시 좌표 이동
  2. 상태 갱신      상호작용 애니메이션, 액자 평면화 정도, 해골 왜상 정도 계산
  3. 그림자 패스    광원 위치에서 큐브맵 6면에 거리 렌더링
  4. 피킹 패스      화면 중앙 1×1 픽셀에 오브젝트 ID 렌더링 → glReadPixels
  5. 메인 패스      현재 공간 렌더링 → 액자 구멍 스텐실 기록 → 다른 공간을 스텐실 영역에만 렌더링
  6. UI 패스        ImGui 해설 패널 · 조준점
```

- 모든 오브젝트는 `init()` / `draw(ShaderProgram*)` 인터페이스를 따르고, `main.cpp`가 각 오브젝트의 동작 함수를 호출합니다.
- 오브젝트별 셰이더는 각자의 재질 계산을 유지하면서, 공통으로 **Blinn-Phong + 스포트라이트**, **큐브맵 그림자(PCF)**, **액자 평면화**, **포털 클립** 함수를 사용합니다.
- 정점 셰이더 공통 처리: 모델 행렬 → (전시장에서 볼 때) 액자 평면화 → `gl_ClipDistance` 클립 → 뷰 · 투영
- 프래그먼트 셰이더 공통 처리: 재질 색 → 확산 · 반사광 → 스포트라이트 감쇠 → 그림자 비율 적용

**프레임 흐름도**

```mermaid
flowchart TD
    subgraph INIT["초기화 (1회)"]
        I1["오브젝트 init()<br/>정점 · 법선 · UV 생성"] --> I2["VAO / VBO / EBO 업로드<br/>텍스처 생성 · 로드"]
        I2 --> I3["ShaderManager<br/>셰이더 로드"]
        I3 --> I4["충돌 상자 · 카메라 · 광원 설정"]
    end
    subgraph FRAME["매 프레임"]
        F1["1. 입력 처리<br/>이동 · 회전 · 충돌 · 포털 통과"] --> F2["2. 상태 갱신<br/>애니메이션 · 평면화 · 왜상 정도"]
        F2 --> F3["3. 그림자 패스<br/>큐브맵 6면 거리 렌더링"]
        F3 --> F4["4. 피킹 패스<br/>중앙 1×1 픽셀 ID 렌더링"]
        F4 --> F5["5. 메인 패스<br/>현재 공간 + 스텐실 포털"]
        F5 --> F6["6. UI 패스<br/>ImGui 해설 패널"]
        F6 --> F7["화면 출력<br/>glfwSwapBuffers"]
        F7 -->|다음 프레임| F1
    end
    INIT --> FRAME
```

**셰이더 공통 처리 흐름**

```mermaid
flowchart LR
    subgraph VS["정점 셰이더 (공통)"]
        direction TB
        V1["로컬 정점"] --> V2["모델 행렬"]
        V2 --> V3["액자 평면화<br/>(전시장에서 볼 때)"]
        V3 --> V4["gl_ClipDistance<br/>포털 클립"]
        V4 --> V5["뷰 · 투영 행렬"]
    end
    subgraph FS["프래그먼트 셰이더 (공통)"]
        direction TB
        S1["재질 색<br/>(텍스처 · 절차적)"] --> S2["Blinn-Phong<br/>확산 + 반사"]
        S2 --> S3["스포트라이트 감쇠"]
        S3 --> S4["큐브맵 그림자<br/>PCF"]
        S4 --> S5["최종 색"]
    end
    VS --> R["래스터화"] --> FS
```

---

## 기본 기능 구현 사항

### 1. 닫힌 전시 공간

| 공간 | 사용 기술 | 관련 파일 |
|---|---|---|
| 그림 속 방 | 바닥 · 벽 · 커튼을 메시로 구성, 바닥은 프래그먼트 셰이더에서 코스마티 문양을 절차적으로 생성 + 대리석 얼룩 텍스처, 커튼은 다마스크 무늬 텍스처 | `background.cpp`, `background_mesh_*shader.glsl` |
| 미술관 전시장 | 벽 · 바닥 · 액자 · 조명을 박스 메시로 조합, 액자 구멍을 통해 방과 연결 | `Gallery.cpp`, `gallery_mesh_*shader.glsl` |

- 두 공간은 같은 월드 안에서 x = 50 떨어진 좌표에 배치하고, 이동 가능 영역을 제한해 닫힌 공간으로 만들었습니다.

**공간 구성 흐름**

```mermaid
flowchart TD
    A["방 메시<br/>바닥 · 벽 · 커튼"] --> C["같은 월드 좌표계"]
    B["전시장 메시<br/>벽 · 바닥 · 액자 · 조명"] --> C
    C --> D["x = 50 떨어진 위치에 배치"]
    D --> E["이동 가능 영역 제한<br/>(닫힌 공간)"]
    E --> F["액자 구멍으로만 연결"]
```

### 2. 오브젝트 모델링 (14종, 외부 모델 파일 없음)

공통 파이프라인: **형태 정의(수식 · 프리미티브 조합 · 시뮬레이션) → 정점/법선/UV 생성 → GPU 버퍼 업로드 → 모델 행렬로 배치 → 오브젝트 셰이더로 렌더링**

| 오브젝트 | 모델링 기술 | 담당 | 관련 파일 |
|---|---|---|---|
| 탁자 | 박스 프리미티브 조합 | 이승언 | `Table.cpp` |
| 카펫 | 격자 메시를 상판 모서리에서 원호로 굽힘(수평 R·sin(d/R), 아래 R·(1−cos(d/R))) + 처짐 · 물결 · 주름 함수, 카펫 텍스처 | 이승언 | `Carpet.cpp` |
| 토르케툼 | 박스 · 원기둥 · 쐐기 원판(높이 H + R·tan ε) · 링 프리미티브, 부품별 계층 모델 행렬 | 이승언 | `Torquetum.cpp` |
| 스탠딩 카메라(광원) | 박스 부품으로 삼각대와 본체 구성, 광원 위치와 방향에 맞춰 배치 | 이승언 | `StandCamera.cpp` |
| 천구의 | 구 + 링 + 받침, 별 지도 텍스처(4096×2048)를 코드로 생성(격자 · 황도 · 별자리) | 박서현 | `CelestialGlobe.cpp` |
| 원통 해시계 | 단면 곡선을 축 둘레로 회전시킨 회전체(lathe) 메시 | 박서현 | `CylinderDial.cpp` |
| 사분의 | 사분원 눈금판 + 추 | 박서현 | `Quadrant.cpp` |
| 다면체 해시계 | 잘린 피라미드 다면체, 면마다 해시계 문양 절차적 생성 | 박서현 | `PolyhedralSundial.cpp` |
| 해골 | SDF(타원체 · 캡슐)를 smooth min/max로 합성 → Surface Nets 메시화, 주변 가림(AO) 기반 색 | 박서현 | `Skull.cpp` |
| 류트 | 회전 프로파일 + 리브 단위 몸통(타원체 법선), 베지어 곡선 튜브 현, 나무결 셰이더 | 이동헌 | `lute.cpp` |
| 책 2권 | 종이 다발 시뮬레이션으로 페이지 곡면 생성, 가죽 노멀 맵, 페이지 이미지 텍스처 | 이동헌 | `book.cpp` |
| 지구의 | UV 구 + 지도 텍스처 + 손잡이 축 | 이동헌 | `globe.cpp` |
| 플루트 케이스 | 원기둥 관을 GJK 충돌 판정으로 쌓아 배치, 구멍은 fragment discard | 이동헌 | `pipe_bundle.cpp` |
| 컴퍼스 | 회전체 부품 조합 | 이동헌 | `compass.cpp` |

**오브젝트 생성 · 렌더링 흐름**

```mermaid
flowchart TD
    A["형태 정의<br/>수식 · 프리미티브 · 시뮬레이션 · SDF"] --> B["정점 · 법선 · UV 생성<br/>(CPU)"]
    B --> C["GPU 버퍼 업로드<br/>VAO / VBO / EBO"]
    C --> D["모델 행렬로 배치<br/>(계층 행렬 포함)"]
    D --> E["오브젝트 셰이더 렌더링"]
    E --> F["화면"]
```

### 3. 재질 및 텍스처

| 종류 | 적용 대상 | 방식 |
|---|---|---|
| 이미지 텍스처 | 카펫, 바닥 대리석 얼룩, 커튼 무늬, 책 페이지, 지구의 지도 | stb_image로 로드 → `glTexImage2D` → 셰이더에서 UV 샘플링 |
| 절차적 텍스처 | 천구의 별 지도, 다면체 해시계 문양 | CPU에서 픽셀 계산 후 텍스처 생성 |
| 절차적 셰이더 | 코스마티 바닥 문양, 류트 나무결 | 프래그먼트 셰이더에서 위치 좌표로 직접 계산 |
| 노멀 맵 | 책 가죽 표지 | 셀룰러 노이즈 높이 맵 → 노멀 계산 → dFdx/dFdy로 탄젠트 축을 구해 노멀 기울임 |
| 재질 파라미터 | 전체 | 오브젝트 · 부품별 색 · 반사 강도 · shininess를 uniform으로 지정 |

**텍스처 · 재질 흐름**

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

### 4. 조명

- **광원**: 장면 정면의 스탠딩 카메라 위치에 점광원 + 스포트라이트 방향 설정
- **Blinn-Phong**: H = normalize(L + V), 반사광 = ks · max(N·H, 0)^shininess, 확산광 = kd · max(N·L, 0)
- **스포트라이트 감쇠**: spot = clamp((dot(−L, lightDir) − cosOuter) / (cosInner − cosOuter), 0, 1)
- 모든 오브젝트 셰이더가 같은 조명 uniform을 사용하도록 `ShaderManager`에서 일괄 설정

**조명 계산 흐름**

```mermaid
flowchart TD
    A["N, L, V 계산"] --> B["확산광<br/>kd · max(N·L, 0)"]
    A --> C["하프 벡터 H = normalize(L + V)<br/>반사광 ks · max(N·H, 0)^s"]
    B --> D["합산"]
    C --> D
    D --> E["스포트라이트 감쇠<br/>(cosOuter ~ cosInner)"]
    E --> F["그림자 비율 곱하기"]
    F --> G["+ 환경광 → 최종 색"]
```

### 5. 상호작용 · 네비게이션 · UI

| 구성 | 사용 기술 | 관련 파일 |
|---|---|---|
| 1인칭 카메라 | 마우스 이동량 × 감도로 yaw/pitch 누적(pitch ±85° 제한), `glm::lookAt`으로 뷰 행렬, `GLFW_CURSOR_DISABLED` | `main.cpp` |
| 이동 | WASD, yaw만 사용한 수평 이동, 속도 × dt, Ctrl 앉기(눈높이 보간) | `main.cpp` |
| 충돌 | 바닥 평면 AABB 히트박스(탁자 · 해골 · 광원 받침) + 플레이어 반지름 0.4 확장, 걸을 수 있는 영역 사각형, x/z 축 분리 검사로 미끄러짐, 액자 모서리 별도 판정 | `main.cpp` |
| 해설 UI | Dear ImGui 패널(이름 · 원제 · 해설 · 가능한 동작), 맑은 고딕 폰트 | `main.cpp` |
| 클릭 상호작용 | 피킹된 오브젝트의 동작 함수를 main에서 호출 | 각 오브젝트 + `main.cpp` |

| 오브젝트 | 상호작용 구현 |
|---|---|
| 토르케툼 | 중앙 기둥 단계 행렬에만 Y축 회전 → 윗부분만 회전, 가속 · 감속 보간 |
| 천구의 | F 자동 회전, 좌/우클릭 유지 수동 회전 |
| 원통 해시계 · 다면체 해시계 | 목표 각도로 보간 회전 |
| 사분의 | 위상 누적 sin 진자 운동 |
| 책 | 미리 계산(bake)한 페이지 포즈 사이를 보간해 펼치기 / 덮기 |
| 지구의 | 각속도 ω(t) = ω0 · e^(−2t)로 감속 정지 |
| 컴퍼스 | 올라감 → 360° 회전 → 내려옴, smootherstep(6t⁵ − 15t⁴ + 10t³) + 쿼터니언 slerp |

**입력 → 이동 → 상호작용 흐름**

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
    I --> K["포털 통과 시 공간 좌표 이동"]
    J --> K
    K --> L["GPU 피킹으로 바라보는 오브젝트 확인"]
    L --> M["ImGui 패널에 이름 · 원제 · 해설 · 동작 표시"]
    M --> N{"좌클릭?"}
    N -->|예| O["main에서 해당 오브젝트 동작 함수 호출"]
```

---

## 추가 기능 구현 사항

### 1. 큐브맵 전방향 그림자 + PCF

- **이유**: 점광원은 사방으로 빛을 내므로 한 방향 그림자 맵으로는 부족
- **파이프라인**
  1. `GL_DEPTH_COMPONENT24` 큐브맵 텍스처를 프레임버퍼에 연결
  2. 광원 위치에서 6방향 뷰 행렬, FOV 90° · 종횡비 1 투영으로 6번 렌더링
  3. 깊이 셰이더에서 (광원까지 거리 / far)를 저장
  4. 메인 패스에서 current = |frag − light|, closest = texture(shadowCube, frag − light).r · far
  5. current − bias > closest 이면 그림자 (bias 0.03으로 shadow acne 방지)
  6. PCF: 20개 오프셋 방향, 반경 (1 + 시점 거리 / far) / 40 으로 샘플링해 평균
- **관련 파일**: `ShadowMap.cpp`, `shadow_depth_*shader.glsl`, 각 오브젝트 프래그먼트 셰이더

**그림자 파이프라인**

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

### 2. 액자 평면화 (3D 공간을 그림처럼 보이게)

- **파이프라인 (정점 셰이더)**
  1. 기준 시점 E: 액자 앞 3.0, 서 있는 눈높이
  2. 정점 P에 대해 d = P − E, 액자 평면 n·x + w = 0과의 교점 t = −(n·E + w) / (n·d)
  3. Q = E + d̂ · (|d|t + 0.04 · (|d| − |d|t)) → 깊이 4%만 남겨 Z-fighting 방지
  4. 최종 위치 = mix(P, Q, flatten)
- **전환 조건**: 액자 정면 거리 · 옆 위치로 목표값 결정, 실제 값은 초당 1.2로 따라가 부드럽게 전환
- **관련 파일**: 각 오브젝트 정점 셰이더, `main.cpp`

**액자 평면화 파이프라인**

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

### 3. 스텐실 포털 (두 공간 연결)

- **파이프라인**
  1. 현재 공간을 평소대로 렌더링
  2. 액자 구멍 사각형을 `glStencilFunc(GL_ALWAYS, 1)`, `GL_REPLACE`로 그려 스텐실 1 기록 (색 · 깊이 쓰기 끔)
  3. 다른 공간을 `glStencilFunc(GL_EQUAL, 1)`로 렌더링 → 구멍 픽셀에만 보임
  4. `gl_ClipDistance[0]`로 액자 평면보다 관람객 쪽 물체 제거
  5. 액자 0.5 이내에서는 두 공간을 잇는 터널 메시로 전환 (근평면 문제 방지)
  6. 플레이어가 액자를 통과하면 다른 공간 좌표로 위치 이동
- **관련 파일**: `Gallery.cpp`, `main.cpp`

**스텐실 포털 파이프라인**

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

### 4. 해골 왜상 (anamorphosis) 정점 셰이더

- **파이프라인 (정점 셰이더)**
  1. 비밀 시점 E: 해골에서 정해진 방향으로 4.0 떨어진 앉은 눈높이
  2. 정점 P를 지나는 광선과 바닥 평면의 교점 t = (planeY − E.y) / (P − E).y
  3. lift = spread · max(farDist − |P − E|, 0)
  4. Q = E + (P − E)·t − normalize(P − E)·lift → 광선 방향으로만 당겨 깊이 순서 보존
  5. 최종 위치 = mix(P, Q, anamorphAmount)
- **원리**: P와 Q가 E에서 출발한 같은 광선 위에 있어 E에서는 원래 해골, 다른 곳에서는 바닥에 늘어진 형체로 보임
- **각도 전환**: 해골 기준 관람 방향각 θ = atan2를 계산, 원작 시점 범위(−25° ~ 120°)를 벗어난 정도에 smoothstep(−15°, 45°)을 적용해 실제 3D 해골로 점진 복원. 액자 속 그림 상태에서는 항상 왜상
- **관련 파일**: `AnamorphSkull.cpp`, `anamorph_mesh_*shader.glsl`, `main.cpp`

**왜상 파이프라인**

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

### 5. GPU ID 피킹

- **파이프라인**
  1. 시저 테스트로 화면 중앙 1×1 픽셀만 활성화
  2. 각 오브젝트를 같은 정점 변형(평면화 · 왜상)을 적용한 채 ID / 255를 R 채널에 출력
  3. `glReadPixels`로 색과 깊이를 읽어 ID 복원 (0 = 없음)
  4. 깊이 선형화: 거리 = 2nf / (f + n − z_ndc(f − n)), n = 0.1, f = 60 → 10 이내만 선택
  5. 선택된 오브젝트를 UI 패널에 표시, 좌클릭 시 동작 함수 호출
- **장점**: 셰이더에서 모양이 바뀌는 물체도 화면에 보이는 그대로 선택
- **관련 파일**: `pick_*shader.glsl`, `main.cpp`

**피킹 파이프라인**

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

### 6. 시뮬레이션 기반 배치

| 대상 | 기술 | 파이프라인 |
|---|---|---|
| 책 페이지 | 위치 기반 제약 반복 | 종이를 점 사슬로 모델링 → 길이 보존 · 굽힘 저항(p[i−1] − 2p[i] + p[i+1] 감소) · 층 분리 제약 반복 → 펼침 각도별 포즈 bake → 애니메이션 시 보간 |
| 커튼 | XPBD 천 시뮬레이션 | 입자 격자 → 거리 제약 Δλ = (L − d − α̃λ) / (w + α̃), α̃ = compliance / Δt² → 주름 안정화 후 메시로 사용 |
| 플루트 관 | GJK 충돌 판정 | 관을 위에서 내리며 GJK(support 함수 · 심플렉스 축소)로 충돌 검사 → 첫 충돌 구간에서 이진 탐색으로 정지 높이 결정 |

**시뮬레이션 파이프라인**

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

### 7. SDF 기반 모델링 (해골)

- **파이프라인**
  1. 두개골 · 얼굴 · 턱 등을 타원체 · 캡슐 거리 함수로 정의
  2. smin(a, b) = min(a, b) − h²k/4 (h = max(k − |a − b|, 0)/k)로 부드럽게 합성, smax로 눈구멍 · 콧구멍 제거
  3. 3D 격자에서 부호가 바뀌는 칸마다 정점 하나(모서리 교차점 평균) 배치 → Surface Nets로 사각형 연결
  4. 주변 가림(AO) 값으로 움푹한 곳을 어둡게 색칠
- **관련 파일**: `Skull.cpp`

**SDF 메시화 파이프라인**

```mermaid
flowchart TD
    A["타원체 · 캡슐<br/>거리 함수"] --> B["smooth min 합성<br/>smax로 구멍 제거"]
    B --> C["3D 격자 샘플링"]
    C --> D["부호가 바뀌는 칸마다<br/>정점 1개 (교차점 평균)"]
    D --> E["Surface Nets<br/>사각형 연결"]
    E --> F["AO 기반 색"]
    F --> G["해골 메시"]
```

### 8. 절차적 노멀 맵 (책 가죽)

- 셀룰러 노이즈 높이 맵 → 이웃 높이 차이로 노멀 계산 → RG 채널 저장 → 셰이더에서 dFdx/dFdy로 탄젠트 · 바이탄젠트를 구해 노멀 기울임
- **관련 파일**: `book.cpp`, `book_mesh_fshader.glsl`

**노멀 맵 파이프라인**

```mermaid
flowchart TD
    A["셀룰러 노이즈<br/>높이 맵"] --> B["이웃 높이 차이로<br/>노멀 계산"]
    B --> C["RG = 노멀, B = 높이<br/>A = 얼룩 텍스처"]
    C --> D["프래그먼트 셰이더 샘플링"]
    D --> E["dFdx / dFdy로<br/>탄젠트 · 바이탄젠트"]
    E --> F["노멀 기울이기"]
    F --> G["조명 계산"]
```

<details>
<summary>착시 원리 그림</summary>

**액자 평면화**: 기준 시점 E에서 정점 P로 향하는 광선과 액자 평면의 교점으로 정점을 이동

![flatten](docs/images/diagram_flatten.jpg)

**해골 왜상**: 비밀 시점 E에서 P를 지나는 광선을 바닥까지 연장한 점 Q로 이동. E에서는 P와 Q가 같은 위치로 보임

![anamorph](docs/images/diagram_anamorph.jpg)

</details>

---

## 개발 환경 및 라이브러리

| 항목 | 내용 |
|---|---|
| OS | Windows 10 / 11 (x64) |
| IDE | Visual Studio 2026 (플랫폼 도구 집합 v145) |
| 언어 | C++20, GLSL 330 |
| 그래픽스 API | OpenGL 3.3 Core Profile |

| 라이브러리 | 용도 |
|---|---|
| [GLFW](https://www.glfw.org/) | 창 생성, 입력 처리 |
| [GLAD](https://glad.dav1d.de/) | OpenGL 함수 로딩 |
| [GLM](https://github.com/g-truc/glm) | 벡터 · 행렬 연산 |
| [Dear ImGui](https://github.com/ocornut/imgui) 1.93 | 해설 UI |
| [stb_image](https://github.com/nothings/stb) | 이미지 텍스처 로딩 (실습 시간 제공) |

라이브러리 헤더와 `glfw3.lib`는 저장소의 `include/`, `lib/`, `imgui/`에 포함되어 있어 별도 설치가 필요 없습니다. UI 폰트는 Windows 기본 글꼴인 맑은 고딕을 사용합니다.

---

## 다운로드 및 실행

### 방법 1. 실행 파일로 바로 실행

1. [Releases](https://github.com/26-Computer-Graphics/3dGraphics/releases)에서 실행 파일 zip을 내려받습니다.
2. 압축을 풀고 폴더 안의 `3dGraphics.exe`를 실행합니다.
3. `exe`, `assets` 폴더, `.glsl` 셰이더 파일이 모두 같은 폴더에 있어야 합니다.

> `VCRUNTIME140.dll`이 없다는 오류가 나오면 [Microsoft Visual C++ 재배포 패키지(x64)](https://aka.ms/vc14/vc_redist.x64.exe)를 설치하세요.

### 방법 2. 소스에서 빌드

```bash
git clone https://github.com/26-Computer-Graphics/3dGraphics.git
```

1. Visual Studio에서 `3dGraphics.slnx`를 엽니다.
2. 구성을 `Release` · `x64`로 선택합니다.
3. `F5`로 빌드 후 실행합니다. (작업 디렉터리가 프로젝트 폴더로 설정되어 있어 셰이더와 `assets`를 바로 찾습니다)

> Visual Studio 2022를 사용하는 경우 프로젝트 속성 → 일반 → 플랫폼 도구 집합을 `v143`으로 변경하세요.

---

## 조작법

| 키 | 동작 |
|---|---|
| `W` `A` `S` `D` | 이동 |
| 마우스 | 시점 회전 |
| `Ctrl` | 앉기 (해골 비밀 시점) |
| 좌클릭 | 바라보는 사물과 상호작용 |
| `F` | 천구의 자동 회전 켜기/끄기 |
| 좌/우클릭 유지 | 천구의 수동 회전 |
| `ESC` | 종료 |

---

## 프로젝트 구조

```
3dGraphics/
├─ main.cpp                    렌더링 루프, 카메라, 충돌, 피킹, UI, 상호작용 연결
├─ ShaderManager / ShaderProgram   셰이더 로드 및 공통 uniform 설정
├─ ShadowMap                   큐브맵 그림자
├─ Gallery                     미술관 전시장, 액자, 포털
├─ Skull / AnamorphSkull       해골 SDF 모델링 / 왜상 배치
├─ Table / Carpet / Torquetum / StandCamera
├─ CelestialGlobe / CylinderDial / Quadrant / PolyhedralSundial
├─ lute / book / globe / pipe_bundle / compass
├─ background                  바닥, 커튼, 방 배경
├─ texture_image               stb_image 기반 이미지 로더
├─ Geometry / Primitives       공용 메시 생성 함수
├─ *_vshader.glsl / *_fshader.glsl   오브젝트별 셰이더
├─ assets/                     이미지 텍스처
├─ include/ · lib/ · imgui/    외부 라이브러리
└─ docs/images/                README 이미지
```

---

## 팀원 및 역할

| 이름 | 담당 |
|---|---|
| 박서현 | 위 선반 천문 기구 (천구의 · 원통 해시계 · 사분의 · 다면체 해시계), 해골 SDF 모델링, 해당 상호작용 |
| 이동헌 | 아래 선반 사물 (류트 · 책 2권 · 지구의 · 플루트 케이스 · 컴퍼스), 바닥 셰이더, 커튼 천 시뮬레이션 |
| 이승언 | 탁자 · 카펫 · 토르케툼 · 광원, 전시장 · 포털 · 액자 평면화, 왜상 셰이더, 조명 · 그림자, 카메라 · 충돌 · 피킹 · UI, 코드 통합 |

---

## 출처 및 생성형 AI 사용 고지

- **원작**: Hans Holbein the Younger, 「The Ambassadors」(1533), National Gallery, London. 퍼블릭 도메인 (Wikimedia Commons, Google Art Project)
- **생성형 AI 이미지 텍스처**: 바닥 대리석 얼룩, 커튼 다마스크 무늬, 책 페이지 그림, 지구의 지도, 카펫
- **생성형 AI 코드 보조**: 코드 작성 · 디버깅 보조에 생성형 AI(Claude)를 사용했습니다.
- **코드로 직접 생성한 요소**: 모든 메시, 천구의 별 지도, 바닥 문양, 다면체 해시계 문양, 가죽 노멀 맵
- **참고 자료**: [LearnOpenGL](https://learnopengl.com/) (Joey de Vries) – Point Shadows, Stencil testing

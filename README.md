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
3. [기술 한눈에 보기](#기술-한눈에-보기)
4. [전체 렌더링 파이프라인](#전체-렌더링-파이프라인)
5. [개발 환경 및 라이브러리](#개발-환경-및-라이브러리)
6. [다운로드 및 실행](#다운로드-및-실행)
7. [조작법](#조작법)
8. [프로젝트 구조](#프로젝트-구조)
9. [팀원 및 역할](#팀원-및-역할)
10. [출처 및 생성형 AI 사용 고지](#출처-및-생성형-ai-사용-고지)

상세 문서: [기본 기능 구현 사항](docs/BASIC_FEATURES.md) · [추가 기능 구현 사항](docs/ADVANCED_FEATURES.md) · [오브젝트 상호작용](docs/INTERACTIONS.md)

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

조준점으로 사물을 가리키면 해설 패널이 뜨고, 좌클릭하면 사물마다 정해진 동작이 실행됩니다.

| 토르케툼 | 컴퍼스 |
|:---:|:---:|
| <img src="docs/images/interactions/torquetum.gif" width="420" alt="토르케툼"> | <img src="docs/images/interactions/compass.gif" width="420" alt="컴퍼스"> |

8종 전체의 동작과 예시는 [오브젝트 상호작용](docs/INTERACTIONS.md) 문서에 있습니다.

---

## 기술 한눈에 보기

### 기본 기능 → [자세히 보기](docs/BASIC_FEATURES.md)

| 구성 | 핵심 기술 |
|---|---|
| 닫힌 전시 공간 | 그림 속 방과 미술관 전시장, 두 개의 닫힌 공간 |
| 오브젝트 모델링 (14종) | 모두 직접 메시 모델링: 프리미티브 조합, 회전체(lathe) 메시, 거리 함수(SDF) 메시화, 계층 모델 행렬 |
| 재질 · 텍스처 | 이미지 텍스처(stb_image)와 코드로 만든 텍스처 · 셰이더 무늬 · 노멀 맵 |
| 조명 | Blinn-Phong + 스포트라이트 |
| 이동 · 충돌 | WASD · 마우스 1인칭 이동, 앉기, AABB 충돌 처리 |
| UI · 상호작용 | ImGui 해설 패널, [클릭 상호작용 8종](docs/INTERACTIONS.md) |

### 추가 기능 → [자세히 보기](docs/ADVANCED_FEATURES.md)

| 기능 | 핵심 기술 |
|---|---|
| 큐브맵 전방향 그림자 + PCF | 광원에서 6방향 깊이를 큐브맵에 저장해 사방의 그림자를 계산하고, 주변 20방향을 평균 내 경계를 부드럽게 함 |
| 왜상(anamorphosis) 정점 셰이더 | 비밀 시점에서 뻗은 광선을 따라 해골 정점을 바닥으로 옮기고, 관람 각도에 따라 실제 해골로 서서히 복원 |
| 스텐실 포털 + 액자 평면화 | 액자 구멍을 스텐실 버퍼에 표시해 다른 공간을 그 영역에만 그리고, 기준 시점의 광선을 따라 정점을 액자 평면으로 옮겨 멀리서는 평면 그림처럼 보이게 함 |
| GPU ID 버퍼 피킹 | 화면 중앙 한 픽셀에 오브젝트 번호를 색으로 그려 바라보는 오브젝트를 판별 |
| 시뮬레이션 기반 배치 | 책 페이지는 종이 시뮬레이션, 커튼은 XPBD 천 시뮬레이션, 플루트 관은 GJK 충돌 판정으로 배치 |

---

## 전체 렌더링 파이프라인

기능별 단계와 흐름도는 [기본 기능](docs/BASIC_FEATURES.md) · [추가 기능](docs/ADVANCED_FEATURES.md) 문서에 정리했습니다.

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

- 모든 오브젝트는 `init()` / `draw(ShaderProgram*)` 인터페이스를 따르고, `src/main.cpp`가 각 오브젝트의 동작 함수를 호출합니다.
- 오브젝트별 셰이더는 각자의 재질 계산을 유지하면서, 공통으로 **Blinn-Phong + 스포트라이트**, **큐브맵 그림자(PCF)**, **액자 평면화**, **포털 클립** 함수를 사용합니다.

<details>
<summary>흐름도: 프레임 흐름</summary>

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

</details>

<details>
<summary>흐름도: 셰이더 공통 처리 흐름</summary>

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

라이브러리 헤더와 `glfw3.lib`는 저장소의 `third_party/include/`, `third_party/lib/`, `third_party/imgui/`에 포함되어 있어 별도 설치가 필요 없습니다. UI 폰트는 Windows 기본 글꼴인 맑은 고딕을 사용합니다.

---

## 다운로드 및 실행

### 방법 1. 실행 파일로 바로 실행

1. [Releases](https://github.com/26-Computer-Graphics/3dGraphics/releases)에서 실행 파일 zip을 내려받습니다.
2. 압축을 풀고 폴더 안의 `3dGraphics.exe`를 실행합니다.
3. 실행 파일 옆에 `assets/`와 `shaders/` 폴더가 있어야 하므로, 압축을 푼 폴더 구성을 그대로 유지합니다.

> `VCRUNTIME140.dll`을 찾을 수 없다는 오류는 Visual C++ 런타임이 없는 PC에서 나타나며, [Microsoft Visual C++ 재배포 패키지(x64)](https://aka.ms/vc14/vc_redist.x64.exe)를 설치하면 해결됩니다.

### 방법 2. 소스에서 빌드

```bash
git clone https://github.com/26-Computer-Graphics/3dGraphics.git
```

1. Visual Studio에서 `3dGraphics.slnx`를 엽니다.
2. 구성을 `Release` · `x64`로 선택합니다.
3. `F5`로 빌드 후 실행합니다. 빌드하면 `shaders/`와 `assets/`가 출력 폴더에 자동으로 복사되어, `x64\Release`의 `3dGraphics.exe`도 바로 실행할 수 있습니다.

> Visual Studio 2022에서는 프로젝트 속성 → 일반 → 플랫폼 도구 집합을 `v143`으로 바꾸면 빌드할 수 있습니다.

---

## 조작법

| 키 | 동작 |
|---|---|
| `W` `A` `S` `D` | 이동 |
| 마우스 | 시점 회전 |
| `Ctrl` | 앉기 |
| 좌클릭 | 바라보는 사물과 상호작용 |
| `F` | 천구의 자동 회전 켜기/끄기 |
| 좌/우클릭 유지 | 천구의 수동 회전 |
| `ESC` | 종료 |

---

## 프로젝트 구조

```
3dGraphics/
├─ 3dGraphics.slnx / .vcxproj    Visual Studio 솔루션과 프로젝트
├─ README.md
├─ src/
│  ├─ main.cpp                   렌더링 루프, 입력, UI, 상호작용 연결
│  ├─ objects/
│  │  ├─ upper_shelf/            천구의, 원통 해시계, 사분의, 다면체 해시계, 토르케툼
│  │  ├─ lower_shelf/            류트, 책, 지구의, 플루트 케이스, 컴퍼스
│  │  └─ skull/                  해골 모델과 왜상 배치
│  ├─ scene/                     전시장, 탁자, 카펫, 배경, 광원 모형
│  ├─ rendering/                 셰이더 관리와 그림자
│  └─ common/                    공용 메시 생성과 이미지 로더
├─ shaders/                      오브젝트별 GLSL 셰이더
├─ assets/                       이미지 텍스처와 원본 리소스
├─ docs/
│  ├─ BASIC_FEATURES.md          기본 기능 구현 사항
│  ├─ ADVANCED_FEATURES.md       추가 기능 구현 사항
│  ├─ INTERACTIONS.md            오브젝트 상호작용
│  └─ images/                    문서 이미지 · 상호작용 GIF
└─ third_party/
   ├─ include/                   GLFW, GLAD, GLM, stb_image 헤더
   ├─ lib/                       GLFW 라이브러리
   ├─ imgui/                     Dear ImGui와 라이선스
   └─ glad.c                     OpenGL 함수 로더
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

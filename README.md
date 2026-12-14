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

상세 문서: [기본 기능 구현 사항](docs/BASIC_FEATURES.md) · [추가 기능 구현 사항](docs/ADVANCED_FEATURES.md)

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

## 기술 한눈에 보기

### 기본 기능 → [자세히 보기](docs/BASIC_FEATURES.md)

| 구성 | 핵심 기술 |
|---|---|
| 닫힌 전시 공간 | 그림 속 방 + 미술관 전시장, 액자 구멍으로만 연결 |
| 오브젝트 모델링 (14종) | 프리미티브 조합, 회전체(lathe), 계층 모델 행렬, SDF, 시뮬레이션. 외부 모델 파일 없음 |
| 재질 · 텍스처 | 이미지 텍스처(stb_image), 절차적 텍스처 · 셰이더, 노멀 맵 |
| 조명 | Blinn-Phong + 스포트라이트 |
| 상호작용 · 네비게이션 · UI | 1인칭 카메라, AABB 충돌, 클릭 상호작용 8종, ImGui 해설 패널 |

### 추가 기능 → [자세히 보기](docs/ADVANCED_FEATURES.md)

| 기능 | 핵심 기술 |
|---|---|
| 큐브맵 전방향 그림자 + PCF | 점광원 6면 깊이 큐브맵, 20방향 샘플링, bias로 shadow acne 방지 |
| 액자 평면화 | 기준 시점 광선을 따라 정점을 액자 평면으로 투영 |
| 스텐실 포털 | 액자 구멍을 스텐실로 표시해 다른 공간을 합성 |
| 해골 왜상 | 비밀 시점 광선을 따라 정점을 바닥으로 투영, 각도별 점진 전환 |
| GPU ID 피킹 | 중앙 1픽셀 ID 렌더링 + 깊이 선형화 |
| 시뮬레이션 기반 배치 | 종이 시뮬레이션, XPBD 천, GJK 충돌 쌓기 |
| SDF 기반 모델링 | smooth min/max + Surface Nets |
| 절차적 노멀 맵 | 셀룰러 노이즈 + 화면상 미분 탄젠트 |

---

## 전체 렌더링 파이프라인

> 파이프라인: 데이터(정점 · 텍스처 · 입력)가 화면에 그려지기까지 거치는 처리 단계의 순서입니다. 기능별 단계와 흐름도는 [기본 기능](docs/BASIC_FEATURES.md) · [추가 기능](docs/ADVANCED_FEATURES.md) 문서에 정리했습니다.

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
- 정점 셰이더 공통 처리: 모델 행렬 → (전시장에서 볼 때) 액자 평면화 → `gl_ClipDistance` 클립 → 뷰 · 투영
- 프래그먼트 셰이더 공통 처리: 재질 색 → 확산 · 반사광 → 스포트라이트 감쇠 → 그림자 비율 적용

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
3. 실행 파일 옆에 `assets/`와 `shaders/` 폴더가 있어야 합니다. 이 구조로 빌드하면 두 폴더가 출력 폴더에 자동으로 복사됩니다.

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
├─ 3dGraphics.slnx / 3dGraphics.vcxproj   Visual Studio 솔루션과 프로젝트
├─ README.md
├─ src/
│  ├─ main.cpp                         렌더링 루프, 입력, UI, 상호작용 연결
│  ├─ objects/
│  │  ├─ upper_shelf/                  천구의, 해시계, 사분의, 토르케툼
│  │  ├─ lower_shelf/                  류트, 책, 지구의, 피리 묶음, 컴퍼스
│  │  └─ skull/                        해골 모델과 왜상 배치
│  ├─ scene/                          전시장, 탁자, 카펫, 배경, 광원 모형
│  ├─ rendering/                      셰이더 관리와 그림자
│  └─ common/                         공용 메시 생성과 이미지 로더
├─ shaders/                           오브젝트별 GLSL 셰이더
├─ assets/                            이미지 텍스처와 원본 리소스
├─ docs/
│  ├─ BASIC_FEATURES.md                기본 기능 구현 사항
│  ├─ ADVANCED_FEATURES.md             추가 기능 구현 사항
│  └─ images/                         문서 이미지
└─ third_party/
   ├─ include/                        GLFW, GLAD, GLM, stb_image 헤더
   ├─ lib/                            GLFW 라이브러리
   ├─ imgui/                          Dear ImGui와 라이선스
   └─ glad.c                          OpenGL 함수 로더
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

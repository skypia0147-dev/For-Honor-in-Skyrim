# For Honor in Skyrim

**버전 2.0.0** · [English](README_EN.md)

포아너 영웅들의 전투 동작을 스카이림의 모든 근접 무기에 넣는 MCO 무브셋입니다. 플레이어와 NPC가 같은 무브셋과 패리를 씁니다.

2.0부터는 Papyrus 스크립트 없이 SKSE 플러그인(`ForHonorInSkyrim.dll`)으로 동작합니다. Payload Interpreter가 더는 필요 없고, NBTP - MCO와 함께 쓰면 비헤이비어 도구(Nemesis·Pandora)와 SCAR도 필요 없습니다.

## 요구 사항

- SKSE
- Address Library for SKSE Plugins
- [Animation Injector](https://www.nexusmods.com/skyrimspecialedition/mods/197945) **1.1.9 이상**(과 그 요구 사항)
- Open Animation Replacer
- [Animation Motion Revolution](https://www.nexusmods.com/skyrimspecialedition/mods/50258)
- MCO 공격을 재생하는 모드, 다음 중 하나
  - **NBTP - MCO** 1.0.0 이상(권장): NBTP - AMCO와 NBTP - ADXP 중 하나. 비헤이비어 도구가 필요 없고, SCAR 없이도 NPC가 콤보를 이어 갑니다
  - Attack - MCO: MCO 비헤이비어 패치(Nemesis·Pandora)와 MCO Universal Support가 필요합니다. 이 무브셋에는 SCAR용 데이터가 없어 NPC가 콤보를 이어 가지 않습니다
- 선택: Precision (공격 판정 설정이 들어 있음)

이제 필요 없는 것: Payload Interpreter, Behavior Data Injector, Dynamic Animation Casting, dTry's Key Utils, SkyUI(MCM 없음).

## 설치

1. 1.x를 쓰고 있었다면 먼저 지웁니다.
2. 이 모드와 요구 사항을 설치합니다.
3. NBTP - MCO를 쓴다면 Nemesis·Pandora에서 MCO 항목을 끄고 다시 생성합니다. 비헤이비어 도구를 더 쓰지 않는다면 그 출력물을 지웁니다.
4. Attack - MCO를 쓴다면 Nemesis·Pandora에서 MCO 항목을 켜고 생성합니다.

1.x 세이브에서 이어 해도 됩니다. 1.x가 플레이어에게 남긴 주문·특전은 불러올 때 지웁니다.

## 무브셋

든 무기에 따라 영웅의 무브셋이 고릅니다.

| 무기 | 영웅 |
|---|---|
| 맨손 | Brawler |
| 한손 검 | Centurion |
| 한손 검 + 방패 | Warlord |
| 한손 검 + 단검 | Peacekeeper |
| 한손 검 + 한손 무기 | Aramusha |
| 카타나 | Orochi |
| 한손 도끼 / + 방패 | Varangian Guard |
| 메이스 / + 방패 | Afeera |
| 도끼·메이스 쌍수 | Berserker |
| 단검 / + 방패 / 쌍수 | Nu Xia |
| 양손검 | Warden |
| 양손도끼 | Raider |
| 워해머 | Jormungandr |

창·레이피어·할버드 같은 무기 종류 키워드가 붙은 무기는 제외됩니다(카타나는 `WeapTypeKatana` 키워드로 고릅니다).

- **방향 무브셋**: 공격을 시작할 때 누른 이동 키(앞·좌·우·뒤)에 따라 다른 콤보가 나옵니다
- **콤보 분기**: 일부 공격 뒤 짧은 시간 안에 이어 치면 다른 연계로 갈라집니다

## 전투

- **패리**: 공격 동작의 패리 구간에 막으면 자동으로 반격하고 스태미나를 돌려받습니다. 막은 자리에서 불꽃이 공격자 쪽으로 튑니다
- **카운터**: 공격 동작에 붙은 막기 구간에 막으면 지금 치던 공격이 그대로 반격이 됩니다
- **후속타**: 패리나 큰 경직으로 적을 무너뜨린 직후 파워어택이 마무리 동작으로 바뀝니다. 플레이어는 후속타가 맞을 때까지 그 적을 향합니다
- **방향 경직**: 맞은 공격의 방향대로 경직 동작이 나옵니다
- **닷지**: 회피 동작 중 잠깐 무적입니다
- **히트스톱**: 패리·닷지에 성공하면 화면이 잠깐 멈춥니다
- **파워어택 연출**: 무기 빛·소리·먼지

## 설정

`SKSE\Plugins\ForHonorInSkyrim.ini`

| 키 | 기본값 | 뜻 |
|---|---|---|
| `[HitStop] bEnabled` | true | 히트스톱 켜기 |
| `[HitStop] fFactor` | 0.05 | 멈추는 동안의 게임 속도(작을수록 강함) |
| `[HitStop] fSeconds` | 0.12 | 멈추는 길이(실제 시간, 초) |
| `[Stagger] fTriggerAngle` | 90 | 바짝 붙어 타격이 잡히지 않을 때 정면 좌우 몇 도까지 경직을 걸지 |
| `[Debug] bDebugLog` | false | 판단 과정을 `ForHonorInSkyrim.log`에 기록 |

## 호환성

- BFCO와는 함께 쓰지 않습니다
- 애드온(Kyoshin·Highlander·Black Prior·Lawbringer·Nobushi)은 2.0에 맞춘 판이 필요합니다

## 라이선스

`ForHonorInSkyrim.dll`은 GNU GPL 3.0 자유 소프트웨어입니다. 라이선스와 함께 쓴 라이브러리의 고지는 `LICENSE.txt`·`THIRD_PARTY_NOTICES.txt`에 있습니다.

## 빌드

[BUILDING_KO.md](BUILDING_KO.md)

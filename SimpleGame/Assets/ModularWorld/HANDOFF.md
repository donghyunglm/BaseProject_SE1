# 다른 구현 작업으로 넘길 리소스와 월드 규격

## 현재 상태

이 패키지는 Blender에서 제작한 초기 조립형 리소스와 월드 초기 데이터다. 현재 C++ 게임의 GLB 렌더링,
5개 마을·NPC 100명·동물 100마리, 리젠·NPC 이동·소문 전달·분위기 모니터링에 연결되어 있다.
실제 연결 구조와 조작·검증 방법은 docs/Blender_리소스_게임_연동.md를 따른다.

## 파일 진입점

| 파일 | 용도 |
|---|---|
| `Source/human_civilian.blend` | 민간인 인간형 부위, 공용 인간 리그, 12개 액션 |
| `Source/human_guard.blend` | 주인공·경비병용 부위와 액션 |
| `Source/human_technician.blend` | 정비사 의상·배낭 부위와 액션 |
| `Source/tiger.blend` | 호랑이형 사족보행 리그와 액션 |
| `Source/canine.blend` | 개과 사족보행 리그와 액션 |
| `Source/deer.blend` | 사슴과 사족보행 리그와 액션 |
| `Source/environment_parts.blend` | 건축·가구·생활도구·자연물 32개 조립 부품 |
| `Source/world_layout_5_villages.blend` | 5개 마을, NPC 100명, 동물 100마리의 배치 확인 씬 |
| `Exports/*.glb` | 메시·스킨·머터리얼·애니메이션을 포함하는 교환용 파일 |
| `Definitions/animation_graph.json` | 동작별 길이, 걷기·뛰기 조합, 회전·점프 전환 기준 |
| `Definitions/human_parts.json` | 교체 가능한 인간 부위와 장착 뼈 이름 |
| `Definitions/animals.json` | 동물 식성·성향과 뒷다리 관절 구조 |
| `Definitions/building_assemblies.json` | 작은 집·긴 집·작업장 조립 예시 |
| `Definitions/world_layout.json` | 월드 크기, 마을·집·연결로와 초기 분위기 |
| `Definitions/npcs.json` | 마을당 20명의 이름·역할·외형 조합·이동 일정 |
| `Definitions/wildlife_spawns.json` | 마을 사이 몹 총 100마리와 리젠 기준 |
| `Definitions/rumor_and_atmosphere.json` | 이동에 의한 소문 전파와 분위기 통계 규격 |
| `asset_manifest.json` | 리소스 수량과 파일 구조 검증 결과 |

## 월드 규모

- 전체 기준 영역: 300m × 300m. 마을 5개를 순환 연결한다.
- 각 마을 주민 20명, 총 100명. 주인공은 NPC 수에서 제외한다.
- 마을 안전구역 반지름: 18m.
- 이웃 마을 중심 간 거리: 110m. 안전구역 경계 사이 길이: 74m.
- 이동 속도 3.7m/s일 때 경계 사이 이동은 약 20초다. 중심에서 중심까지는 약 29.7초다.
- 전투·장애물·가감속을 제외한 계산값이므로 게임 좌표 단위와 이동 속도에 맞춰 최종 보정한다.
- 마을 사이 몹은 전체 합계 100마리로 정의한다. 연결로 5개에 각각 20마리를 배치한다.
- 리젠 대기시간은 4~8초. 사망 위치와 다른 곳에 재배치하며 플레이어 25m 이내, 화면 안, 마을 안전구역,
  도달 불가능한 지면과 점유된 위치는 제외한다. 적절한 위치가 없으면 대기열에서 재시도한다.

## 소문 전파

목격 NPC가 사건 ID와 출처를 기억한다. 전령·운반꾼·상인이 경로를 실제로 이동하여 다른 마을에 도착하고,
주변 NPC와 대화했을 때 정보가 전파된다. 단순 월드 시간 경과나 마을 상태 변경으로 즉시 전역 전파하지 않는다.
원거리 시뮬레이션도 경로 이동 거리와 도착 시간을 계산해야 하며, 도착 전에는 상대 마을이 알 수 없다.
동일 사건 ID는 중복 전달을 제거하고 신뢰도·전달 경로·유효기간을 유지한다.

## 마을별 모니터링 추가 항목

기존 `settlements[]` 항목은 유지하고 `atmosphere`를 추가한다. 게임 대시보드에도 분위기와 체류·이동 인원을 표시한다.

- `dominant_mood`: 주요 분위기
- `fear`, `hope`, `solidarity`, `tension`, `anger`, `safety`, `rumor_pressure`: 0~100 점수
- `mood_distribution`: 분위기별 인원 분포
- `sample_npc_count`: 통계에 반영된 현재 마을 체류 NPC 수
- `last_aggregate_world_time_seconds`: 마지막 집계 시각
- `last_delivered_rumor_event_id`: 마지막으로 도착한 소문 사건
- 마을 상위 항목의 `resident_population`, `present_npc_count`, `traveling_resident_count`로 주민과 체류 인원을 구분한다.

초기 파일의 분위기 수치는 초기 스냅샷이다. 구현 후에는 실제 체류 NPC 상태의 평균과 분포로 갱신한다.

## 애니메이션 연결 시 확인

걷기·뛰기는 정규화한 보행 위상을 맞춰 전환하고, 수치는 `animation_graph.json`을 읽는다. 회전에는 quaternion
slerp를 사용하고 회전 액션의 루트 회전은 캐릭터 방향에 한 번만 반영한다. 전체 점프 클립의 시각적 루트 상승과
게임 물리 높이를 동시에 적용하지 않는다.

초기 메시와 동작은 저폴리 프로토타입 수준이다. 버텍스 그룹을 통한 스켈레탈 변형이 포함되어 있으며,
관절 접합부는 단일 관절 중심의 단순 가중치를 사용한다. 최종 사용 전 발 접지·미끄러짐·의상 간섭과
게임 속도에 맞춘 재생률 및 전환을 확인해야 한다.

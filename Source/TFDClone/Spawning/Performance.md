# 스폰 처리 최적화 (1인 검증 기준)

변경 범위는 Spawning 폴더다. 적 AI, GAS, GameMode, 맵, Data Asset은 수정하지 않는다.
기존 트리거/StartBattle/StopBattle 연결과 서버 생성·이동 복제 규칙을 유지한다.
오브젝트 풀링은 구현하지 않았다. 적의 사망·재사용 초기화 규약이 필요하므로 별도 작업이다.

## 처리 흐름

0.25초 타이머는 구간과 배치 수를 결정하고 생성 요청만 등록한다.
대기 요청이 있을 때만 Director Tick을 켜고 다음 단계를 프레임별로 처리한다.

1. 후보 위치 계산, NavMesh 투영, 플레이어 거리·캡슐 충돌 검사 (게임 스레드)
2. FindPathAsync로 완전한 경로 확인 (엔진 비동기 처리)
3. 완료 콜백에서는 결과만 보관 (게임 스레드, 여기서는 액터를 생성하지 않음)
4. 타깃 생존·이동, 경로 유효성, 현재 플레이어 거리·충돌을 재확인
5. 제한된 수의 SpawnActorDeferred/FinishSpawning 실행 (게임 스레드)

경로 검증에 통과해도 플레이어가 크게 이동하거나 경로/위치가 무효화되면 재탐색한다.
재시도에는 기존 Position Attempts와 요청의 원래 만료 시각을 적용한다.
작업 지연으로 생성 타이밍이 몇 프레임 달라질 수 있으므로 실제 배치 전달량과 지연도 확인한다.

## Director의 Spawning → Performance 설정

| 설정 | 기본값 | 의미 |
| --- | --- | --- |
| Use Async Pathfinding | true | 경로만 비동기로 확인. false도 대기열·프레임 분산은 유지 |
| Max Position Checks Per Frame | 4 | 후보 검사와 생성 직전 최종 검사를 합친 상한 |
| Max Spawn Attempts Per Frame | 2 | 최종 검사/생성 시도 상한. 최종 검사 실패도 포함 |
| Max Concurrent Path Requests | 4 | 현재 대기열에서 진행 중인 비동기 경로 요청 상한 |
| Max Pending Spawn Requests | 32 | 모든 단계의 생성 요청을 합친 상한 |
| Spawn Request Timeout | 3초 | 게임 시간 기준 요청 유효 기간 |
| Spawn Work Budget Ms | 1ms | 게임 스레드 대기열 처리의 소프트 예산 |
| Max Anchor Movement During Query | 150cm | 경로 검사 시작 이후 타깃 이동 허용 거리 |

시간 예산은 실행 중인 개별 엔진 호출을 중간에 끊지 않는다. 무거운 생성/검사 한 번으로 초과할 수 있다.
생성 예약 수는 PendingSpawns.Num()이다. 후보/경로/생성 대기를 중복 계산하지 않는다.
요청 추가 시 생존 수 + 예약 수가 상한을 넘지 않게 하고, 실제 생성 직전 생존 상한을 다시 확인한다.
풀에 보관된 적은 없으며 기존처럼 사망/제거된 적만 생존 목록에서 제외한다.

## 취소 규칙

- Stop, 자연 종료, EndPlay: 요청과 예약 정리, Tick 중단, 실행 가능한 경로 취소
- 구간 전환: 이전 구간 요청을 폐기하고 새 구간 설정으로 요청
- 요청 만료/실패/타깃 사망: 예약 해제. 놓친 배치를 무제한 누적하지 않음
- AbortAsyncFindPathRequest는 엔진 대기열에서 이미 실행 중인 작업까지 강제로 종료하지 않음
- 따라서 취소 이후 도착하는 결과는 전투 세대, 단조 증가하는 요청 ID, 경로 쿼리 ID로 무시
- 상한이 낮아졌을 때 기존 생존 적을 강제로 제거하지 않는 규칙은 유지
- 종료 시 기존 생존 적을 남기는 규칙도 유지

## 진단 및 비교

서버 로컬 Getter: GetPendingSpawnCount(), GetPendingPathCount().
실행 중 서버 Director의 Details: Last Frame Position Checks, Last Frame Spawn Attempts,
Expired Spawn Requests, Failed Spawn Requests. 만료/실패 수는 시작 시 초기화된다.

Unreal Insights CPU 스코프:

- TFD_SpawnSchedule / TFD_EnqueueSpawns
- TFD_ProcessSpawnQueue / TFD_PrepareSpawnCandidate / TFD_CheckSpawnLocation
- TFD_SpawnPathResult / TFD_SpawnEnemyActor
- TFD_SyncSpawnPath (비동기 옵션 OFF일 때)

이전 커밋의 구현과 비교할 때 같은 맵/프로필/해상도/캐릭터/처치 패턴을 사용한다.
Draw Debug와 적의 대량 로그도 같은 조건으로 맞추고, 동일 조건에서 여러 번 측정한다.
Async OFF/ON 비교는 '분산 처리 중 동기 경로 vs 비동기 경로' 비교이며 이전 구현 전체를 재현하지 않는다.
평균 FPS뿐 아니라 서버 GameThread 프레임 시간(P95/P99), 생성 시점의 스파이크,
실제 생성 수량/지연, 만료/실패 수, 메모리를 기록한다. 적이 적게 나와서 빨라진 결과는 개선으로 판단하지 않는다.
성능 개선율은 아직 측정하지 않았다.

## 검증

자동 테스트: Automation RunTests TFD.Spawning

2026-12-31 검증: TFDCloneEditor Win64 Development 빌드 성공, TFD.Spawning 자동 테스트 5개 통과.
결과 로그: Saved/Logs/SpawnQueueTests.log. 실제 NavMesh 맵의 처리량·프레임 시간 비교는 미실행.

Queue 테스트는 NavMesh 없는 독립 월드에서 예약 상한, 프레임당 검사 제한, 실패 해제,
부분/완전 경로 콜백, 잘못된 쿼리 ID, 중단 후 늦은 결과, 재시작, 요청 만료,
구간 전환, 생존 시간 완료를 검증한다. 경로 결과는 제어된 테스트 입력이며 실제 NavMesh 통합 검증을 대신하지 않는다.

1인 PIE 추가 확인:

1. 기존 트리거 진입 → 생성 시작, 생존 상한 및 처치 후 보충 확인
2. 좁은 길/벽/분리된 NavMesh → 접근 가능한 위치에만 생성, 실패 시 강제 생성 없음
3. 플레이어 이동/사망 중 비동기 완료 → 안전 거리 유지, 사망한 플레이어 주변 추가 생성 없음
4. 구간 변경 및 Stop 직전 다수 요청 → 종료 이후 늦은 생성 없음
5. 맵 종료 및 재진입 → 이전 요청의 결과가 새 전투에 적용되지 않음
6. 같은 설정으로 Async OFF/ON 비교 후 기본값 ON으로 복귀

멀티플레이 실행 테스트는 이번 범위에서 제외한다. 서버 전용 실행과 기존 복제 설정은 유지한다.

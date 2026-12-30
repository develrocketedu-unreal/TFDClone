# 적 스폰 시스템 사용법

추적/공격/사망 판정은 `ATFDEnemyBase` 및 팀원이 만드는 파생 클래스에 맡긴다.
스폰 시스템은 생성 시점, 수량, 위치, 시간대별 생성 압력만 관리한다.
모든 실행 로직은 C++이며 블루프린트 그래프와 Data Asset은 필수가 아니다.

## 파일별 역할

| 파일 | 역할 |
| --- | --- |
| `Source/TFDClone/Spawning/TFDEnemySpawnProfile.h/.cpp` | 시간표, 적 클래스와 선택 가중치, 생성 거리, 설정 검증 |
| `Source/TFDClone/Spawning/TFDEnemySpawnDirector.h/.cpp` | 서버 타이머, 수량 제한, 위치 탐색, 생성, 사망/제거 추적 |
| `Source/TFDClone/Spawning/TFDBattleStartTrigger.h/.cpp` | 생존 플레이어의 영역 진입을 확인해 서버 GameMode에서 전투 시작 |
| `Source/TFDClone/Spawning/Tests/` | 시간 경계, 잘못된 설정, 시작/중단과 중복 관리자 자동 테스트 |

## 스폰만 단독 테스트하기: 블루프린트 노드 불필요

전투 시작·중단까지 테스트하려면 [BattleFlow.md](BattleFlow.md)를 따른다. 아래 Auto Start 방식은 스폰 단독 확인용이며 GameMode 전투 시작과 함께 사용하지 않는다.

1. C++ 프로젝트를 Editor 타깃으로 빌드한다. 새 UCLASS가 추가되었으므로 에디터가 열려 있다면 종료 후 일반 빌드하고 다시 연다.
2. 플레이 가능한 바닥과 플레이어가 있는 **지역 테스트 맵**을 준비한다.
3. `NavMeshBoundsVolume`을 배치해 이동/생성 영역을 포함시킨다. 에디터에서 P 키로 바닥의 녹색 NavMesh를 확인한다.
4. C++ 클래스 `TFDEnemySpawnDirector` 액터를 맵에 하나 배치한다.
5. Details의 `Auto Start`, `Draw Debug`를 켠다. `Spawn Profile`은 비워 두어도 된다.
6. PIE로 실행한다. 서버 화면에서 생성된 적의 위치에 초록색 캡슐이 표시된다. 실행 중 World Outliner에서도 `TFDEnemyBase`를 확인할 수 있다.

기본 적은 기존 `ATFDEnemyBase`다. 메시와 AI를 추가하지 않았기 때문에 캐릭터 외형이나 추적/공격은 표시되지 않는다. 디버그 캡슐은 서버 전용이며 전용 서버에서는 클라이언트 화면에 보이지 않는다.

기본 생성 거리는 플레이어로부터 1,200~1,800cm(12~18m)다. 테스트 바닥과 NavMesh가 이 범위를 포함해야 한다. 기존 카메라 시야 밖에 생성될 수 있으므로 PIE의 Eject/Outliner로 확인할 수 있다.

Auto Start는 맵 BeginPlay부터 시간을 센다. 실제 게임에서는 끄고 서버의 `ATFDCloneGameMode::StartBattle()`을 호출한다. 이 함수가 배치된 Director의 `StartSpawning()`을 호출한다. 전원 준비/전멸/접속 종료를 자동 감지하는 로직은 별도 연결이 필요하다.

## C++에서 전투 시작·중단하기

맵에 Director를 정확히 하나 배치하고 Auto Start를 끈다. 공통 GameMode에 아래 API를 구현했다. 맵 진입 시 자동 호출하지 않으므로 허브에서는 시작하지 않는다.

```cpp
#include "TFDCloneGameMode.h"

// 서버의 준비 완료 판정 시점 (GetWorld()를 사용할 수 있는 클래스 내부):
if (ATFDCloneGameMode* Mode = GetWorld()->GetAuthGameMode<ATFDCloneGameMode>())
{
    if (!Mode->StartBattle())
    {
        // LogTFDBattle / LogTFDSpawning에서 실패 이유를 확인한다.
    }
}

// 서버의 전멸/중도 종료 판정 시점에 별도로 호출:
// Mode->StopBattle();
```

GameMode는 중단/생존 완료 후 같은 월드에서 재시작을 허용하지 않는다. 테스트를 반복하려면 PIE를 종료하고 다시 실행한다. `OnBattleStateChanged`는 서버 전용 C++ 알림이며, 생존 완료는 보스 처치나 최종 클리어와 다르다.

Director의 저수준 `StartSpawning()`은 BeginPlay 이후 서버에서만 성공한다. `StopSpawning()`은 신규 생성만 중단한다. 스폰 단독 테스트에서는 직접 재시작할 수 있지만, 전투 연결 후에는 GameMode API를 사용한다. 일시정지/이어하기 API는 아니다.

## C++로 설정 바꾸기

기본 시간표는 `UTFDEnemySpawnProfile` 생성자에 있다. 숫자는 테스트용이며 확정 밸런스가 아니다.

```cpp
// 시작 시간(초), 생성 간격(초), 한 번에 생성할 수, 동시 생존 상한
AddPhase(0.f,   4.f, 3, 30);
AddPhase(180.f, 3.f, 4, 50);
AddPhase(420.f, 2.f, 5, 70);
AddPhase(660.f, 1.5f, 6, 90);
```

한 지역만 다른 설정이 필요하면 `NewObject`로 프로필을 만들어 Start 전에 지정할 수 있다. 별도 Data Asset을 에디터에서 만들어 지정해도 같은 코드가 실행된다. Data Asset에는 블루프린트 노드가 없다.

```cpp
UTFDEnemySpawnProfile* Profile = NewObject<UTFDEnemySpawnProfile>(SpawnDirector);
Profile->Phases.SetNum(1);          // 빠른 테스트용 단일 구간
Profile->SurvivalDuration = 20.f;   // 20초 후 종료 이벤트 확인
Profile->MinSpawnDistance = 500.f;
Profile->MaxSpawnDistance = 900.f;
Profile->Phases[0].EnemiesPerBatch = 2;
Profile->Phases[0].MaxAliveEnemies = 6;
SpawnDirector->SpawnProfile = Profile;
SpawnDirector->StartSpawning();
```

시작할 때 프로필을 복사하므로 진행 중에 원본 값을 바꾸어도 현재 전투에 반영되지 않는다. 종료하고 재시작하면 새 설정을 읽는다. 기존 Data Asset에 이미 저장된 값은 C++ 생성자 변경으로 자동 덮어쓰지 않는다.

`EnemyClass`를 팀원의 C++ 적 클래스로 교체하거나 서로 다른 적 종류를 `Enemies` 배열에 추가한다. `Weight`가 3과 1인 두 종류라면 매번 선택될 확률은 각각 75%, 25%다. 기본 설정은 적 종류 하나만 사용한다.

## 실행 규칙

- 0.25초 타이머에서 경과 시간과 구간을 확인한다. 매 프레임 Tick을 사용하지 않는다.
- 첫 구간과 새 구간 진입 시 즉시 한 배치를 시도한다. 그 후 해당 구간의 생성 간격을 사용한다.
- 판정 시간은 게임 시간이며 구간 전환/종료는 타이머 해상도에 따라 다음 갱신에서 처리된다. 종료 시간을 넘긴 상태에서는 생성하지 않는다.
- 수량과 생존 상한은 파티 전체 기준이다. 플레이어 수를 자동으로 곱하지 않는다.
- 실제 생성 예산은 `min(배치 수, max(0, 상한 - 생존 수))`다. 상한을 낮춰도 이미 존재하는 적은 강제로 제거하지 않는다.
- 플레이어별 순환 배분으로 생성 기준점을 선택한다. 관전 또는 `State.Dead` 플레이어는 기준점에서 제외한다. 스킬 선택/개인 무적 상태는 제외하지 않는다.
- 모든 현재 플레이어 Pawn과 최소 수평 거리를 확보한다. 화면 밖 생성 여부는 검사하지 않는다.
- 원환 안의 임의 위치를 NavMesh에 투영하고, 최대 거리/플레이어 안전 거리/적 캡슐 충돌/플레이어까지 완전한 경로를 검사한다.
- 경로 검사는 적 클래스의 NavAgent 설정을 사용한다. 서로 크기가 다른 적은 지원 Agent와 NavMesh 설정도 맞춰야 한다.
- 위치 탐색은 적 한 마리당 최대 `PositionAttempts`회다. 실패하면 건너뛰며 실패 수량과 지연된 배치를 누적하지 않는다.
- 적은 서버에서 Deferred Spawn으로 만들고 사망/EndPlay를 구독한 다음 FinishSpawning한다. 충돌하는 위치에는 강제로 생성하지 않는다.
- 적 액터와 이동을 복제하도록 설정한다. 적의 능력치·애니메이션·공격 등의 복제는 적/전투 담당자의 책임이다.
- 생존 목록에 실제 등록된 적만 제거하므로 사망 후 EndPlay가 와도 중복 차감하지 않는다. 시체는 생존 상한에서 제외되지만 충돌이 남아 있으면 위치 검사에 영향을 줄 수 있다.

## 팀원과 연결할 부분

| 연결점 | 의미 |
| --- | --- |
| `ATFDEnemyBase::OnEnemyDied(Enemy, Killer)` | 현재 기존 이벤트를 그대로 구독한다. 사망 확정 시 서버에서 호출하는 규약을 유지한다. |
| `OnEnemySpawned` | 생성과 BeginPlay가 완료된 생존 적을 서버에 알린다. 생성 전 능력치 초기화 이벤트는 아니다. |
| `OnSurvivalFinished` | 기본 840초 도달 후 스폰을 중단하고 한 번 호출한다. 보스전 담당 GameMode가 구독한다. 수동 Stop에서는 호출하지 않는다. |
| `OnSpawningStopped` | 실행 중 수동/비정상 중단 시 한 번 호출한다. GameMode 상태를 Stopped로 맞춘다. 생존 완료와 액터 EndPlay는 별도 처리한다. |
| `IsEligibleSpawnAnchor()` | 플레이어 사망/관전 규약이 달라지면 파생 클래스에서 변경할 수 있다. |
| `GetElapsedSeconds()` 등 Getter | 복제된 시작 시각/진행 상태/생존 수/구간 번호를 클라이언트 UI가 읽을 수 있다. 클라이언트 시간은 GameState 동기화에 따른 표시용 값이다. |

`OnEnemySpawned`, `OnSurvivalFinished`는 C++ 델리게이트이며 서버에서만 발생한다. UI용 클라이언트 이벤트가 필요하면 GameState 등에서 따로 전달한다.

스폰 기준 플레이어를 적의 공격 대상으로 강제 지정하지 않는다. 추적 대상 선택, AIController 생성, 공격, 체력 초기화/시간별 능력치 배율, 사망 연출, 경험치/아이템 보상, 보스전 이동은 구현 범위에 포함하지 않는다.

14분 종료 후 기존 적을 남길지 제거할지는 기획 결정이므로 자동으로 파괴하지 않는다. 상한/간격/종류 변화가 현재 구현한 시간별 난이도 조정이다.

## 확인 항목

자동 테스트 이름: `TFD.Spawning` (Session Frontend의 Automation 또는 콘솔 `Automation RunTests TFD.Spawning`).

플레이 테스트에서는 다음 항목도 확인한다.

1. NavMesh 없는 맵: 적 생성 실패, 무한 루프나 강제 생성 없음.
2. 좁은 맵/벽/분리된 NavMesh: 접근 가능한 위치에만 생성.
3. 작은 상한: 적 수가 상한에서 멈추고, 적 사망/Destroy 후 다음 주기에 생성 재개.
4. 20초 단일 구간: 종료 이벤트 한 번, 이후 신규 생성 없음. 수동 Stop에서는 종료 이벤트 없음.
5. 2인 이상 PIE: 서버에서 한 번만 생성되고 적 액터가 클라이언트에도 존재. 클라이언트의 Start 호출은 실패.
6. 사망/관전/접속 종료: 해당 플레이어를 기준점에서 제외. 스킬 선택 중에는 전투 시간 계속 진행.

현재 위치/경로 검사는 동기식이며 후보 재시도 횟수와 배치 수로 작업량을 제한한다. 목표 적 수로 프로파일링한 후 프레임 분산 생성이나 풀링 도입을 결정한다.

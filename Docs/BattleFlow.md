# 전투 시작·중단 연결

`ATFDCloneGameMode`가 맵의 `ATFDEnemySpawnDirector`를 제어한다. 스폰 프로필과 적 AI는 기존 설정을 사용한다. 블루프린트 그래프 추가는 필요 없다.

## 에디터 설정

1. 에디터를 종료하고 `TFDCloneEditor / Development Editor / Win64` 구성으로 일반 빌드한다. 새 반영 타입이 있으므로 이번 변경은 Live Coding 대신 일반 빌드를 사용한다.
2. 기존 스폰 테스트 맵을 연다.
3. 배치된 `TFDEnemySpawnDirector`는 하나만 두고 **Auto Start를 끈다**. 기존 `DA_SpawnTest`, 각 구간의 `BP_DarkKnight`, NavMesh는 유지한다. Draw Debug는 선택 사항이다.
4. World Settings의 GameMode Override 또는 프로젝트 기본 GameMode가 `TFDCloneGameMode` 파생 클래스인지 확인한다. 기존 `BP_ThirdPersonGameMode`가 해당 부모를 사용한다면 그대로 쓴다. 플레이어 Pawn/Controller 설정을 유지한다.
5. 맵을 저장하고 Standalone 또는 Listen Server 방식으로 PIE를 실행한다. 플레이어를 직접 조작할 수 있는지 확인한다.

## 영역에 진입하여 전투 시작 (테스트용 GameMode 불필요)

`ATFDBattleStartTrigger`는 플레이어가 박스 영역에 들어왔을 때 서버의 `StartBattle()`을 호출한다. 별도 블루프린트 노드는 필요 없다. 테스트용 `BP_EnemySpawnTestGameMode` 대신 기존 `BP_ThirdPersonGameMode`를 사용할 수 있다. 단, 엔진 기본 `GameModeBase`나 무관한 GameMode에서는 동작하지 않으며 `TFDCloneGameMode` 상속이 필요하다.

1. 에디터 종료 후 Editor 타깃으로 일반 빌드한다. 새 C++ 액터 클래스가 추가되었다.
2. 통합 테스트 맵의 GameMode Override를 `BP_ThirdPersonGameMode`로 지정한다. 프로젝트 기본 GameMode가 이것이라면 None으로 두어도 된다. 팀원 맵이 다른 GameMode를 사용한다면 플레이어 설정과 부모 클래스를 먼저 확인한다.
3. 해당 GameMode의 `Auto Start Battle For Testing`을 끈다. Director의 `Auto Start`도 끈다. 두 자동 시작 기능이 꺼져 있어야 진입 전까지 대기한다.
4. `TFDEnemySpawnDirector`를 맵에 하나 배치하고 Spawn Profile을 지정한다. 프로필의 적 클래스와 NavMesh도 확인한다.
5. 콘텐츠 브라우저의 C++ Classes → TFDClone → Spawning에서 **TFDBattleStartTrigger**를 맵으로 드래그한다. 일반 Trigger Box가 아닌 이 C++ 클래스를 배치한다.
6. TriggerBox 컴포넌트의 Box Extent 또는 액터 Scale로 영역을 조정한다. 박스가 플레이어 캡슐 높이와 겹쳐야 한다. 진입 테스트를 위해 Player Start는 영역 밖에 둔다. 영역은 실행 중 기본적으로 보이지 않는다.
7. 저장 후 플레이하고 박스 영역으로 이동한다. 그때부터 생존 시간과 적 스폰이 시작된다. 생성 위치는 기존 프로필대로 플레이어 주변이며, 박스 위치가 적 생성 위치가 되는 것은 아니다.

플레이어 캡슐은 Pawn 충돌 채널, Query 충돌, Generate Overlap Events를 사용하고 트리거의 WorldDynamic 채널을 무시하지 않아야 한다. 기본 설정을 변경한 캐릭터에서는 이 항목을 확인한다.

동작 규약:

- 서버에서만 실행한다. 호스트와 클라이언트 중 생존 플레이어 한 명이 들어오면 파티 전투를 시작한다. 전원 준비/전원 진입 조건은 아니다.
- 적, 관전 Pawn, 사망 태그가 있는 플레이어는 시작시키지 않는다.
- 겹침 이벤트와 0.25초 확인 타이머를 사용한다. 영역 안에서 시작하거나 Possess가 늦게 완료돼도 영역 안에 남아 있으면 시작할 수 있다.
- 영역을 나가도 중단하지 않는다. 시작 후 타이머와 트리거 충돌을 해제하며 재진입/전투 종료 후 재시작하지 않는다.
- 잘못된 GameMode, Director 누락/중복, 프로필 오류 등으로 시작에 실패하면 반복 호출하지 않고 `LogTFDBattleTrigger`에 안내를 남긴다. 설정을 수정하고 PIE를 다시 실행한다. GameMode가 Waiting이면 콘솔 수동 시작도 가능하다.
- 나중에 정식 준비 시스템으로 전환할 때는 맵의 트리거를 제거하고 준비 완료 코드에서 기존 `StartBattle()`을 호출한다.

검증 순서: 영역 밖에서 Waiting 유지 → 진입 시 InProgress/스폰 시작 → 재진입 시 시간 초기화 없음 → 중단/완료 후 재진입해도 재시작 없음. 2인 실행에서는 클라이언트 플레이어가 먼저 진입해도 서버에서 한 번만 생성되는지 확인한다. 아직 트리거 빌드 및 PIE 실행 검증은 수행하지 않았다.

## 테스트용 자동 시작

GameMode에 `Auto Start Battle For Testing` 옵션을 추가했다. 기본값은 꺼짐이며 Shipping 빌드에서는 무시한다. 활성화하면 0.25초마다 Director와 플레이어 준비 여부를 확인하고 기존 `StartBattle()`을 한 번 호출한다. **한 명의 조작 가능한 생존 플레이어**를 확인하는 테스트 기능이며 전원 준비 확인 기능은 아니다.

1. 빌드 후 콘텐츠 브라우저에서 기존 `BP_ThirdPersonGameMode`를 찾아 우클릭 → `Create Child Blueprint Class`로 테스트용 자식 `BP_EnemySpawnTestGameMode`를 만든다. 기존 플레이어 Pawn/Controller 설정을 상속하므로 그대로 유지한다.
2. 자식 GameMode를 열고 **Class Defaults**에서 `Auto Start Battle For Testing`을 검색하여 켠다. `Auto Start Wait Timeout`의 기본값은 30초다. Compile 및 Save한다. 노드 추가는 필요 없다.
3. 테스트 맵의 **World Settings → GameMode Override**에 `BP_EnemySpawnTestGameMode`를 지정하고 맵을 저장한다. 다른 맵의 GameMode는 변경하지 않는다.
4. 맵에 Director를 하나만 두고 Director의 **Auto Start는 끈다**. 스폰 프로필/적 클래스/NavMesh 설정은 유지한다.
5. PIE로 플레이한다. 플레이어 Pawn이 준비되면 콘솔 명령 없이 적 스폰이 시작된다.

타임아웃은 게임 시간 기준이다. 제한 시간 내 준비되지 않으면 자동 확인을 종료하고 `LogTFDBattle`에 이유를 남긴다. Director 중복, Director Auto Start 충돌, 프로필 오류도 반복 시도하지 않는다. 설정을 고친 뒤 PIE를 다시 실행하거나 콘솔로 수동 시작한다.

수동 시작 성공, 전투 중단/완료, 맵 종료 시 확인 타이머를 정리한다. 중단 후 자동 재시작하지 않는다. 정식 준비 시스템을 연결할 때는 이 옵션을 끄고 서버의 전원 준비 판정 코드에서 `StartBattle()`을 호출한다.

자동 시작 검증: 옵션 OFF에서는 명령 전까지 Waiting, ON에서는 플레이어 생성 후 InProgress인지 확인한다. 플레이어가 없으면 제한 시간 후 Waiting을 유지해야 한다. Stop 후에는 적이 추가 생성되지 않고 Stopped를 유지해야 한다. 맵 재실행 시에는 새 전투로 시작한다.

## 콘솔 테스트 (테스트용 자동 시작 옵션 OFF)

콘솔만으로 시작을 테스트할 때는 시작 트리거를 배치하지 않거나 영역 밖에서 진행한다. 게임 화면을 클릭한 뒤 콘솔 키(기본 `~`)로 콘솔을 연다. 아래 명령은 개발 빌드 전용이며 클라이언트 화면에서는 실행을 거부한다. 에디터 Output Log의 월드와 혼동하지 않도록 게임 화면 콘솔에서 실행한다.

| 순서 | 명령 | 예상 결과 |
| --- | --- | --- |
| 1 | `tfd.Battle.Status` | `Waiting`, `Spawning=false`. 시작 전 Director=None 표시는 아직 연결하지 않았다는 뜻이다. |
| 2 | `tfd.Battle.Start` | `InProgress`, `Spawning=true`. 이 시점부터 생존 시간이 흐르고 적 생성 시작. |
| 3 | `tfd.Battle.Start` | 중복 시작 거부. 시간/스폰 상태 유지. |
| 4 | `tfd.Battle.Stop` | `Stopped`, `Spawning=false`. 신규 스폰과 경과 시간 정지. |
| 5 | `tfd.Battle.Status` | 중단 상태 확인. 기존 적은 계속 행동하며 죽으면 Alive가 감소할 수 있다. |
| 6 | `tfd.Battle.Start` | 재시작 거부. 새 전투는 PIE를 종료하고 다시 실행한다. |

생존 완료 테스트는 별도 PIE 실행에서 Stop 없이 프로필의 Survival Duration까지 기다린다. 기본값은 840초이며 완료 상태는 `SurvivalCompleted`다. 빠르게 확인하려면 테스트용 프로필을 복제하고 구간을 첫 구간 하나로 줄인 뒤 Survival Duration을 20초로 설정한다. 테스트 후 원래 프로필을 다시 지정한다.

시작 실패 시 Output Log에서 `LogTFDBattle`, `LogTFDSpawning`을 확인한다. Director가 없거나 둘 이상인 경우, Auto Start가 켜진 경우, 조작 가능한 생존 플레이어가 없는 경우, 프로필 검증 실패가 주요 원인이다. 시작 조건 검사에서 실패하면 Waiting을 유지하므로 조건 해결 후 다시 호출할 수 있다.

## 코드 연결 규약

- 서버의 준비 완료 판정 코드가 `StartBattle()`을 호출한다. 최소 한 명의 생존 플레이어 Pawn이 필요하며, 전원 준비 확인 기능 자체는 이번 범위에 포함하지 않는다.
- 서버의 전멸/중도 종료 판정 코드가 `StopBattle()`을 호출한다. 전멸이나 접속 종료를 자동 감지하는 코드는 아직 연결하지 않았다.
- 진행 중 Director를 직접 중단하거나 제거하면 GameMode도 Stopped로 바뀐다.
- 생존 시간 도달 시 GameMode가 SurvivalCompleted로 바뀐다. 보스 생성/맵 이동/보상은 별도 작업이다.
- `OnBattleStateChanged`는 서버 전용 C++ 델리게이트다. 클라이언트 UI 상태 전달은 이후 GameState 복제로 연결한다.
- 전투 제어에는 GameMode API를 사용한다. Director를 직접 재시작하면 GameMode의 상태 관리 규약을 우회하게 된다.
- Stop은 적 제거/AI 정지/플레이어 입력 차단 기능이 아니다. 기존 적과 맵에 미리 배치한 적은 남는다.

## 검증

`TFD.Spawning.Director.Lifecycle` 자동 테스트에 중단 알림의 중복 방지, 실행 전 중단/시작 실패 시 알림 미발생 검사를 추가했다. 빌드 후 `Automation RunTests TFD.Spawning`으로 실행할 수 있다. GameMode 연결과 콘솔 명령은 위 PIE 순서로 확인한다.

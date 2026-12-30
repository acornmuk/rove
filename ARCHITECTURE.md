# Rove 코드 지도

Ubuntu용 GTK4 파일 탐색기다. 입력을 받은 창이 파일 조회·변경을 요청하고 결과를 GTK 목록에 반영한다. 아래 경로는 `src/` 기준이다. 첫 파일의 기호를 찾고, 동작이 경계를 넘을 때만 오른쪽 파일을 읽는다.

| 변경할 동작 | 먼저 읽을 파일과 기호 | 연관 지점 |
|---|---|---|
| USB·SD 식별, 미마운트, 용량 | `storage/devices.cpp` → `storageList`, `Disk::identify`, `Disk::kindName` | `storage/devices.hpp` → `Disk`, `DiskKind` |
| 장치 변경 감지, 마운트 창 | `storage/panel.cpp` → `StorageService`, `watchStorage`, `drawStorage` | `ui/sidebar.cpp` |
| 바로가기, 즐겨찾기, 장치 행 | `ui/sidebar.cpp` → `sidebar`, `updateSidebar`, `togglePin` | `ui/navigation.cpp` → `header` |
| 경로 이동, 뒤로, 선택, 열기 | `ui/navigation.cpp` → `go`, `travel`, `selected`, `open` | `files/load.cpp` |
| 폴더 읽기, 파일명, 숨김 판정, 수정일 표시 | `files/catalog.cpp` → `scan`, `Entry::dateText` | `files/catalog.hpp` → `Entry`, `Catalog` |
| 공통 보기·특수 폴더 보기, 폴더별 정렬 | `files/preferences.cpp` → `viewScope`, `viewName`, `folderPreferences`, `rememberOrder`, `rememberView` | `files/load.cpp` → `load(true)`, `ui/view.cpp` → `buildView` |
| 정렬 기준·방향, 동점 처리 | `files/sort.cpp` → `sortRows` | `files/sort.hpp` → `Order` |
| 정렬 메뉴·열 제목·방향 표시 | `ui/sort.cpp` → `choices`, `sortControls`, `sortMenu`, `updateSort` | `files/load.cpp` → `chooseOrder`, `arrange`, `showRows` |
| 새로고침, 취소, 선택 복원 | `files/load.cpp` → `schedule`, `load` | `files/catalog.cpp` |
| 복사·이동 규칙, 같은 위치·하위 폴더 차단, 충돌 | `files/transfer.cpp` → `transfer` | `files/clipboard.cpp`, `ui/view.cpp` |
| 잘라내기, 붙여넣기 | `files/clipboard.cpp` → `copy`, `paste` | `files/actions.cpp` → `work` |
| 새 폴더, 이름 변경, 휴지통 | `files/actions.cpp` → `prompt` | `files/transfer.cpp` |
| 속성 조회, 이미지·동영상·텍스트·ELF 정보, 폴더 크기, 실행 권한 | `files/properties.cpp` → `inspectBase`, `inspectDetails`, `measureTree`, `setExecutable` | `files/properties.hpp` → `FileProperties`, `FolderStats` |
| 속성 창 | `ui/properties.cpp` → `showPropertiesDialog`, `showProperties` | `ui/commands.cpp`, `files/filemanager.cpp`, `ui/theme.cpp`의 `.prop-*` |
| 단축키, 우클릭 메뉴 | `ui/commands.cpp` → `key`, `menu` | 버튼 안내 문구는 `ui/window.cpp` |
| 검색, 빈 화면, 선택 정보, 마우스 뒤로·앞으로 | `ui/window.cpp` → `build`, `applySearch`, `status` | `ui/commands.cpp` → `toggleHidden` |
| 격자·목록·작은 목록, 창 간 보기 동기화, 선택 위치, 드롭 | `ui/view.cpp` → `reveal`, `changeView`, `syncViews`, `createView`, `setup`, `bind` | `files/clipboard.cpp` |
| 폴더·파일 그림 | `ui/icons.cpp` → `drawIcon` | `ui/theme.cpp`의 `.folder-icon`이 다크 모드에서 `@rove_accent`를 사용한다. |
| 밝은·어두운 테마, 공통 위젯 | `ui/theme.cpp` → `baseCss`, `darkCss`, `applyTheme` | `ui/widgets.cpp` |
| 앱 시작·종료, 새 창 | `main.cpp` → `main` | `ui/window.cpp` → `create`, `stop`, `release` |
| D-Bus 파일 탐색기 서비스(`Show in Files`, 속성) | `files/filemanager.cpp` → `registerFileManager`, `unregisterFileManager` | `main.cpp`, `ui/window.cpp` → `create` |

## 경계와 호출 순서

- `window.hpp`에 창별 GTK 참조와 상태가 있다. 각 기능의 `Window::` 구현은 표의 파일에 있다. `files/catalog`, `files/transfer`, `files/properties`, `storage/devices`는 창 없이 호출할 수 있다. 공통 경로·문자열·GFile 도우미는 `common.hpp`에 있다.
- 이동은 `go → load(true) → arrange → scan → sortRows → post → showRows → g_list_store_splice` 순이다. `load(false)`는 검색어를 유지하고 같은 폴더 내 원본 파일명으로 선택을 복원한다. `store → GtkFilterListModel → sel → view`에서 검색은 현재 폴더에만 적용된다.
- `load(true)`는 `pendingView` 예약과 기존 행을 비우고 `folderPreferences(path)`로 정렬과 보기를 복원한다. 사이드바는 `updateSidebar`로 현재 위치 표시만 바꾼다. `buildView`는 최초 표시와 보기 유형이 달라질 때만 호출한다. 새로고침은 현재 상태를 유지한다.
- `buildView`는 창의 GtkStack에서 해당 스크롤 창을 찾고, 처음 사용할 때만 `createView`로 만든다. 격자(`ViewMode::Grid`), 목록(`ViewMode::List`), 작은 목록(`ViewMode::Compact`) 세 보기 모두 GtkGridView를 쓴다. 목록·작은 목록은 한 열로 제한하고 행 안에 이름·수정일·크기 위젯을 배치한다. 작은 목록은 아이콘 크기를 18×18로 줄이고 행 여백·글꼴을 좁혀 표시한다(`compact`, `compact-view`). 열 수와 스택 표시 대상을 정한 뒤 모델을 연결해 초기 행 생성 비용을 줄인다. 세 보기는 `sel`을 공유하지만 표시 중인 보기에만 연결한다. 전환할 때 이전 보기의 모델을 해제하므로 숨겨진 보기는 모델 변경 신호를 받지 않는다. 다시 표시하면 첫 선택 위치로 이동하고, 선택이 없으면 처음부터 표시한다. 행 구성은 팩토리별 `setup<ViewMode>`에서 결정한다. 보기 이름(`grid`/`list`/`compact`)은 `viewName`에서만 정하며 설정 저장, 스택 자식 이름, 벤치마크 출력이 함께 쓴다.
- 직접 변경하면 `chooseOrder → rememberOrder`, `changeView → rememberView`에서 바뀐 항목만 기록한다. 창들은 메모리의 GKeyFile을 공유한다. `Preferences::changed`가 연속 변경을 모으고 `save`가 스냅샷을 백그라운드에서 교체한다. 저장 중 추가 변경은 다음 쓰기에 반영한다. 마지막 창을 닫아도 저장이 끝날 때까지 GApplication을 유지한다.
- 정렬만 바꾸면 `chooseOrder → applyOrder → arrange`가 창의 `Catalog`를 작업 스레드로 이동해 디스크 조회 없이 순서만 바꾼다. GTK 모델은 기존 행 참조를 유지한다. 작업 중 추가 입력은 최신 `order`로 합쳐 결과 적용 전에 다시 정렬한다. 일반 폴더에서는 폴더를 먼저 표시한다. 크기·확장자 기준에서는 폴더끼리 이름순을 유지한다.
- XDG 다운로드 폴더 자체는 수정 날짜 내림차순과 목록 보기가 기본이다. 이 위치에서 수정 날짜순일 때만 파일과 폴더를 함께 정렬한다. 수정 시각은 `Entry::modifiedUsec`에 마이크로초 단위로 저장한다. 사진·동영상은 각각 격자 보기가 기본이다. 세 위치는 GLib의 XDG 경로와 정확히 일치할 때만 독립적으로 보기를 기억한다. 홈과 일치하거나 비활성화된 경로는 제외한다.
- 일반 폴더와 특수 폴더 하위 디렉터리는 마지막으로 선택한 일반 보기를 공유한다. `changeView`는 현재 창만 즉시 바꾸고 같은 `viewScope`인 다른 창에는 `pendingView`로 최신 보기만 예약한다. `syncViews`의 공유 유휴 작업(`G_PRIORITY_DEFAULT_IDLE`)이 한 번에 보이는 창 하나씩 `applyPendingView`를 호출한다. 숨겨지거나 최소화된 창은 `map`, `notify::is-active`, 서피스의 `notify::state`에서 다시 보일 때 적용한다. 폴더를 이동하면 `load(true)`가 예약을 지우므로 이전 범위의 보기는 적용되지 않는다. 다른 창을 활성화하지 않으며 목록에 있던 포커스는 새 보기에서 유지한다. `stop`은 예약과 서피스 신호를 해제하고 남은 대상이 없으면 유휴 작업을 제거한다. 정렬 기준과 방향은 모든 폴더에서 경로별로 유지한다.
- 상위 폴더 이동(`go`)이나 생성·이름 변경·단일 붙여넣기 성공(`work`) 시 `revealPath`에 대상 경로를 넣는다. `load`가 최신 결과를 적용할 때 현재 필터를 통과한 행에서만 선택을 복원하고 `reveal`로 표시한다. 보기 전환은 첫 선택 위치를 사용한다.
- 검색 Enter는 `applySearch`를 즉시 적용하고 첫 결과로 초점을 이동한다. Esc는 `ui/commands.cpp`의 `key`에서 메뉴, 주소 입력, 검색, 선택 순으로 해제한다. `status`의 단일 선택 정보는 `Entry`에서 가져온다.
- `scan`은 이름이 `.`으로 시작하거나 `~`로 끝나는 항목과 폴더의 `.hidden` 파일에 적힌 항목(`standard::is-hidden`)을 `Entry::hidden`으로 표시한다. 수정일은 `Entry::modifiedSec`만 저장하고 `bind`와 `status`가 `Entry::dateText`를 처음 호출할 때 문자열로 만들어 `Entry::date`에 보관한다. `dateText`는 메인 스레드에서만 호출한다.
- `scan`과 `work`는 작업 스레드에서 실행한다. 화면 변경은 `ui/widgets.cpp`의 `post`로 메인 루프에 보낸다. 완료 시 약한 참조와 `closed`를 검사하고 조회 결과는 현재 `cancel` 토큰과 일치할 때만 적용한다.
- `copy`(및 드래그)의 `provider`는 경로 목록만 보관하는 `RovePathProvider`를 만든다. 줄바꿈 구분 파일 경로(`G_TYPE_STRING`)와 `GDK_TYPE_FILE_LIST`는 요청받은 형식만 `get_value`에서 생성한다. `paste`와 드롭은 `work → transfer`를 공유한다. 드롭은 복사이며 잘라내기 판정은 `isCut`에서 약한 참조 `cutData`와 현재 클립보드 공급자를 비교한다. 클립보드 내용이 바뀌면 이전 공급자는 해제되고 잘라내기도 취소된다. `transfer`는 경로 끝의 슬래시를 정리하고 부모 폴더의 실제 경로와 이름을 비교해 같은 위치로의 복사·이동을 막는다. 마지막 요소가 심볼릭 링크이면 링크 자체를 기준으로 비교한다. 덮어쓰기와 하위 폴더 재귀 복사도 막는다. 일괄 작업 실패 시 이미 처리한 항목은 남는다.
- 앱 시작 시 `installTheme`가 Ubuntu의 `org.gnome.desktop.interface color-scheme` 변경을 구독한다. `prefer-dark`일 때만 기본 CSS 뒤에 다크 색상을 적용한다. 새 창과 대화상자에는 `rove` 클래스를 붙인다.
- 모든 창은 `storage/panel.cpp`의 `StorageService` 하나로 볼륨·마운트 감시, 지연 타이머, 장치 목록을 공유한다. `watchStorage`가 창을 등록하고 첫 창에서 `start`로 감시와 최초 조회를 시작한다. 이후 여는 창은 캐시된 `storageDevices()`를 읽는다. 장치 이벤트는 `schedule → refresh → storageList → 각 창의 sidebar/drawStorage` 순으로 처리하며 조회는 창 수와 관계없이 한 번이다. `updateStorage`도 `refresh`를 호출해 모든 창을 갱신한다. 마운트 표에 GIO 미마운트 이동식 볼륨을 합친다. 빈 `Disk::path`는 미마운트다. 장치 종류는 `DiskKind`로 구분하고 한글 이름은 `kindName`에서만 정한다. 이동식 장치가 앞에 오도록 정렬한다. 창이 닫히면 `stop → release → unwatchStorage`에서 등록을 해제하고, 마지막 창이면 타이머·신호·감시 객체·장치 목록을 정리한다.
- `sidebar`는 `build`, `StorageService::refresh`, `togglePin`에서만 행을 다시 만들고 버튼과 경로를 `sidebarItems`에 기록한다. `updateSidebar`는 디스크 조회나 위젯 생성 없이 `active` 클래스만 바꾼다. 즐겨찾기는 `sharedPins`가 처음 사용할 때 한 번 읽어 모든 창이 공유한다. `togglePin`은 메모리와 파일을 갱신하고 열린 모든 창의 `header`와 `sidebar`를 다시 그린다.
- `stop`은 `close-request`와 `destroy`에서 호출되며 한 번만 실행된다. GTK는 `unrealize` → 자식 위젯 해제 → 창의 `destroy` 순으로 처리하므로 메뉴는 부모 위젯이 남아 있는 `unrealize`에서 `closeMenu`로 해제한다. 메뉴가 닫히면 `closed` 신호에서도 `closeMenu`를 호출한다. `stop` 없이 소멸하면 `~Window`가 `release`로 타이머·감시·취소 토큰을 정리한다.
- 앱 시작(`startup`) 시 `registerFileManager`가 세션 D-Bus에 `/org/freedesktop/FileManager1` 객체를 등록하고 `org.freedesktop.FileManager1` 이름을 점유한다(`ShowFolders`, `ShowItems`, `ShowItemProperties`). `ShowItemProperties`는 전달된 로컬 경로를 모아 부모 창 없이 속성 창 하나를 연다. 속성 창도 GtkApplication에 등록되므로 탐색기 창이 없어도 닫힐 때까지 앱을 유지한다. `ShowItems`와 파일 경로가 전달된 `open`은 부모 폴더를 열고 대상 항목을 `revealPath`로 선택·스크롤하며, 대상이 숨김 항목이면 해당 창의 숨김 파일 표시를 켠다. 종료(`shutdown`) 시 `unregisterFileManager`가 이름 점유와 객체 등록을 해제한다.
- 속성 창은 `showPropertiesDialog → inspectBase`로 기본 정보를 바로 표시하고, 폴더·여러 항목은 `measureTree`, 파일과 유효한 심볼릭 링크는 `inspectDetails`를 작업 스레드에서 실행한다. 작업 스레드는 `PropertiesState`의 약한 참조와 취소 토큰, 복사한 값만 가진다. 결과는 `deliver → post`로 보내고 `closed`가 아닐 때만 위젯에 적용한다. `close-request`와 `destroy`에서 `closed`를 설정하고 작업을 취소한다. libav는 `AVIOInterruptCB`로 같은 토큰을 확인하며 `file` 프로토콜만 허용한다.
- `inspectDetails`는 일반 파일만 열고 이미지·동영상·앱 실행기·텍스트는 MIME 형식으로, ELF는 확장자와 관계없이 파일 머리글로 판별한다. 심볼릭 링크의 형식은 실제 대상의 이름과 내용으로 정한다. 형식에 맞지 않거나 손상된 파일은 해당 구역을 생략한다.
- `measureTree`는 재귀 없이 순회하고 심볼릭 링크를 따라가지 않는다. 하드 링크는 이름마다 파일 수에 넣지만 용량은 한 번만 더한다. 단일 폴더는 자신을 폴더 수에서 제외하고, 여러 항목은 선택한 폴더도 센다. 다른 파일 시스템으로 넘어갈 때 proc·sysfs는 건너뛴다. 읽지 못한 폴더 수는 `FolderStats::unreadable`로 알린다.

## 고정값과 환경 의존성

| 위치 | 변경 기준 |
|---|---|
| `defaults.hpp` | 창·열·타일·아이콘·검색창·대화상자 입력란 크기, 이름·제목·알림·상태 표시 글자 수, 격자 열 수, 검색·파일·장치 갱신 및 설정 저장 지연(ms), 날짜 형식, 비동기 해제 기준, 속성 창 크기·간격·글자 수, 텍스트·동영상 검사 한도, 폴더 크기 갱신 간격(ms). 컴파일 시 결정된다. |
| `files/preferences.cpp` | 사용자 설정 디렉터리의 `rove/folders.ini`의 `[general]`에 공통 `view`(`grid`/`list`/`compact`)를 저장한다. `view`가 없으면 기존 `grid` 불리언을 변환해 읽고, 공통값이 없으면 이전 홈의 값, 없으면 격자를 쓴다. URI 이스케이프한 절대 경로별로 `sort`, `descending`을 저장하고 특수 폴더만 경로별 `view`를 사용한다. 기록 시 이전 `grid` 키는 제거한다. 이전 일반 경로의 개별 `grid`는 무시한다. |
| `ui/sidebar.cpp` | 홈과 기본 폴더는 GLib의 XDG 값이다. 바로가기 순서와 한글 이름은 `folders`에 있다. 즐겨찾기는 사용자 설정 디렉터리의 `rove/pins`에 NUL로 구분한 경로로 저장한다. 실행 중 파일을 직접 수정한 내용은 다시 읽지 않는다. |
| `storage/devices.cpp` | `mediaRoots`는 /media/, /mnt/, /run/media/ 아래의 마운트를 포함한다. 그 밖에서는 일반 블록 장치를 선별한다. 다른 경로의 네트워크 마운트는 빠질 수 있다. Linux sysfs의 size 단위는 512바이트다. USB 리더는 SD 식별 정보가 없으면 USB로 보일 수 있다. |
| `ui/theme.cpp`, `ui/icons.cpp`, `ui/commands.cpp` | 색상·글꼴, 확장자별 그림, 단축키와 한국어 문구는 코드에 있다. 앱 아이콘은 프로젝트 루트의 `rove.svg`다. |
| 루트 `Makefile`의 `LIBAV` | `pkg-config`로 libavformat·libavcodec·libavutil(FFmpeg 5.1 이상)을 찾으면 `ROVE_HAVE_LIBAV`를 정의하고 링크한다. 없으면 속성 창에서 동영상 정보만 빠진다. `make LIBAV=`로 직접 제외할 수 있으며, 설정을 바꿀 때는 `build`를 지우고 다시 빌드한다. |
| 루트 `Makefile`, `rove.desktop.in`, `org.freedesktop.FileManager1.service.in` | `APP`에서 실행 ID·아이콘 이름·데스크톱 ID를 공급한다. 설치 위치는 `PREFIX`이며 기본값은 사용자 홈 아래 `.local`이다. `make install`은 바이너리·아이콘·데스크톱 파일과 사용자 D-Bus 서비스(`org.freedesktop.FileManager1.service`)를 설치하고, `make set-default`는 추가로 `inode/directory` 기본 앱을 Rove로 지정한다. |

## 빌드와 확인

프로젝트 루트에서 C++20, GTK 4.12 이상, gio-unix-2.0, libudev 개발 패키지와 desktop-file-utils를 사용한다. 동영상 정보에는 libavformat·libavcodec·libavutil 개발 패키지가 추가로 필요하지만 필수는 아니다.

```sh
rg -n 'storageList|Disk::identify' src/storage
make -sj4 rove benchmark
./rove
./benchmark
make install PREFIX="$(mktemp -d)"
```

기존 Rove가 실행 중이면 앱 ID가 같아 기존 프로세스가 요청을 받을 수 있다. 새 빌드의 화면은 별도 세션에서 확인하거나 기존 창을 닫은 후 확인한다. 벤치마크는 임시 폴더에 빈 파일 2만 개를 만들고 첫 조회(load)와 이름 역순 재정렬(resort)의 모델 준비 시간과 메인 루프 간격을 측정한다. 이후 20번 번갈아 전환하며 각 `buildView` 호출 직전부터 GTK 프레임 시계의 `after-paint`까지 측정한다. 괄호의 setup은 이 중 동기 호출 시간이다. 첫 목록 생성과 반복 전환을 구분한다. 모니터 표시 지연은 포함하지 않는다. 벤치마크는 `applyOrder`를 호출해 임시 경로를 사용자 설정에 기록하지 않는다. 또한 `gtk_init` 전에 `XDG_CONFIG_HOME`을 임시 폴더로 바꾸고 종료할 때 지우므로 실제 사용자 설정과 관계없이 격자 보기와 이름 오름차순에서 시작한다. GLib은 설정 경로를 처음 읽을 때 고정하므로 전역 객체 초기화에서 `g_get_user_config_dir`를 호출하지 않는다.

`src/files`, `src/storage`, `src/ui` 바로 아래의 cpp는 두 실행 파일에 자동 링크된다. 진입점은 각각 `src/main.cpp`와 루트 `benchmark.cpp`다. 헤더 의존성은 `build/**/*.d`에 생성된다.

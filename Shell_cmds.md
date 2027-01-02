# Axalis 커널 쉘 (ksh) 명령어

명령은 `분류 명령 인자` 순서로 입력합니다.
인자는 공백이나 쉼표로 구분하며, 따옴표로 감싸는 문자열 입력은 지원하지 않습니다.
현재 입력 줄은 최대 63자입니다.
위쪽/아래쪽 화살표로 최근 명령 기록을 최대 3개까지 불러올 수 있습니다.

## 도움말

help
> 명령 분류를 표시합니다.

## 파일

`file crt {name/path} {size(B)} {auth}`
> 지정한 크기와 권한으로 파일을 생성합니다.

`file del {name/path}`
> 파일을 삭제합니다.

`file info {name/path}`
> 파일 이름, 크기, 식별자, 권한, 날짜를 표시합니다.

`file mv {src dir name/path} {name/path} {dst dir name/path}`
> 지정한 파일을 디렉터리 사이에서 이동합니다.

`file chg {name/path} {auth}`
> 파일 권한을 변경합니다.

`file dcrt {name/path} {auth}`
> 현재 디렉터리 아래에 디렉터리를 생성합니다.

`file dir_del {name/path}`
> 디렉터리를 삭제합니다.

`file dir_info {name/path}`
> 디렉터리 정보와 포함된 파일 및 하위 디렉터리를 표시합니다.

`file dmv {name/path} {dst dir name/path}`
> 디렉터리를 다른 디렉터리로 이동합니다.

`file dchg {name/path} {auth}`
> 디렉터리 권한을 변경합니다.

`file scp in {dir name/path}`
> 현재 디렉터리의 하위 디렉터리로 이동합니다.

`file scp out`
> 상위 디렉터리로 이동합니다. 루트에서는 이동하지 않습니다.

`file dsync`
> 마운트된 디스크에 파일 시스템 변경 사항을 동기화합니다.

`file dumut`
> 마운트된 디스크를 언마운트합니다.

`file help`
> 파일 도움말을 출력합니다.

## 프로세스

`proc crt {entry}`
> 지정한 파일을 프로세스로 생성하고 실행합니다.

`proc del {entry}`
> 해당 파일에 연결된 프로세스를 삭제합니다.

`proc info {entry}`
> 해당 파일에 연결된 프로세스 정보를 표시합니다. 일부 상태 정보는 아직 완성되지 않았습니다.

`proc help`
> 프로세스 도움말을 출력합니다.

## 메모리

`mem addr {address}`
> 지정한 절대 주소부터 16바이트를 16진수로 표시합니다.
> 주소는 10진수 또는 `0x`로 시작하는 16진수로 입력합니다. 읽기 허용 범위 밖의 주소는 거부됩니다.

`mem help`
> 메모리 도움말을 출력합니다.

## 시스템

`sys on {target_cpu} {entry_point}`
> 지정한 CPU ID를 지정한 진입 주소에서 시작합니다. 두 값은 10진수로 입력합니다.

`sys off`
> cpu 전원을 끕니다.

`sys shd`
> 시스템 전원을 끕니다.

`sys rbt`
> 시스템을 재부팅합니다.

`sys his`
> 직전에 실행한 명령의 콘솔 출력을 다시 표시합니다. 출력 버퍼는 2048바이트이며, 초과하면 잘린 부분을 표시합니다.

`sys edt {name/path}`
> 비어 있지 않은 파일을 커널 내장 편집기 kedt로 엽니다.

`sys cc {name/path}`
> 컴파일러 프로세스를 실행하고 지정한 경로를 인자로 전달합니다.

`sys help`
> 시스템 도움말을 출력합니다.

## 네트워크

`net rut add {ip}/{bits} {gateway}`
> IPv4 경로를 추가합니다. prefix 길이는 0~32이며 gateway를 `0` 또는 `0.0.0.0`으로 지정하면 직접 연결 경로가 됩니다.

`net rut del {ip}/{bits}`
> 해당 네트워크 경로를 삭제합니다.

`net rut list`
> 등록된 정적 경로를 표시합니다.

`net tcp cnct {ip} {port}`
> 원격 IPv4 주소와 포트로 연결을 시작하고, 할당된 슬롯 번호를 출력합니다.

`net tcp lsn {port}`
> TCP 포트에서 연결을 기다립니다.

`net tcp ulsn {port}`
> TCP 포트의 listen 상태를 해제합니다.

`net tcp cls {idx}`
> 지정한 TCP 연결 슬롯의 종료를 요청합니다. 유효한 슬롯 번호는 0부터 시작합니다.

`net tcp info`
> TCP 연결 슬롯의 상태, 로컬 포트, 원격 IP와 포트를 표시합니다.

`net tcp tx {idx} {text}`
> ESTABLISHED 상태이고 이전 송신이 ACK된 연결 슬롯으로 텍스트를 보냅니다.

`net tcp rst {idx}`
> 지정한 TCP 연결 슬롯을 RST로 강제 종료합니다.

## 아직 동작하지 않거나 미완성인 명령

> `mem heap`, `mem stk`, `mem all`은 명령 형식만 인식하며 정보를 출력하지 않습니다.
> `proc list`, `proc chg`는 아직 동작이 구현되지 않았습니다.
> `dev` 명령 분류는 쉘에 연결되어 있지 않습니다.

### 장치

`dev con`
> 장치를 연결합니다

`dev dcon`
> 장치 연결을 해제합니다

`dev info`
> 장치 정보를 표시합니다.

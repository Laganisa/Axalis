# Axalis

laganisa가 kernel을 공부하기 위해 만드는

공부 목적 toyKERNEL

## 개요

종류 : Microkernel

목적 기기 : QEMU Emulator (v8.2.2)

목적 아키텍처 : ARMv8-A AArch64 (Cortex-A72)

해상도 : 640 * 360 (nHD)

프래임레이트 : 30fps

## 폴더 구조

```txt
AxKernel
asssets/

boot/
    boot.S
    proc.S
    IRV/

include/
    global/
    handler/
    manage/
    tools/
    _defs.h
    _macro.h
    _sect.h
    _types.h

init/
    init_binary.S

src/
    main.c
    frm/
    global/
    handler/
    manage/
    tools/

usr/
    axLib/
    axShell/
    axCompil/
    axBridge/
    
linker.ld
Makefile
README.md
reference.md
```

## 현재 구현되어 있는 기능

- 부팅 및 예외 처리
- 메모리 할당과 메모리 관리자
- 프로세스 관리자와 문맥 전환
- 커널과 프로세스 사이의 시스템 콜
- 파일 관리자와 디스크 파일시스템
- VirtIO 장치와 그래픽 출력
- 기본 L2 네트워크 기능
- 커널 쉘 ksh와 커널 편집기 kedt

## 자세한 정보

Shell 명령어 목록
[shell cmd](./Shell_cmds.txt)

## 빌드

`make`를 실행하면 커널 이미지를 빌드한다.
빌드에는 AArch64용 GCC 툴체인이 필요하다.

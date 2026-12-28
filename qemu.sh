
#!/bin/bash

# ==========================================
# QEMU Launcher
# ==========================================
#
# /*
# QEMU 실행 예시
#   ./qemu.sh none
#   ./qemu.sh gui
#   ./qemu.sh net --net user
#   ./qemu.sh net --net server --port 12345 --name net-server
#   ./qemu.sh net --net client --host 127.0.0.1 --port 12345 --name net-client
#   ./qemu.sh disk --disk axdisk.img
#   ./qemu.sh full --disk axdisk.img --net user --debug --gdb-port 1234
#
# 공통 옵션
#   --name NAME          인스턴스 이름 지정
#   --debug              GDB 디버깅 모드로 시작
#   --gdb-port PORT      GDB 포트 지정 (기본값: 1234)
#
# 디스크 옵션 (disk/full 모드)
#   --disk [FILE]        디스크 이미지 지정 (기본값: axdisk.img)
#
# 네트워크 옵션 (net/full 모드)
#   --net {user|server|client}
#   --host HOST          client 연결 대상 (기본값: 127.0.0.1)
#   --port PORT          네트워크 포트 (기본값: 12345)
#
# 실행 중인 인스턴스 관리
#   ./qemu.sh list
#   ./qemu.sh stop NAME
#   ./qemu.sh stop-all
#   ./qemu.sh help
# */
#

QEMU="qemu-system-aarch64"

MACHINE="virt,gic-version=2,secure=off"
CPU="cortex-a72"
RAM="4G"

KERNEL="build/kernel/kernel8.img"
DEFAULT_DISK="axdisk.img"

DEFAULT_NET_PORT=12345
DEFAULT_GDB_PORT=1234

RUN_DIR=".qemu"

mkdir -p "$RUN_DIR"

# ==========================================
# Management commands
# ==========================================

list_instances() {
    echo "=== QEMU Instances ==="

    local found=0

    for file in "$RUN_DIR"/*.pid; do
        [[ -f "$file" ]] || continue

        found=1
        local name
        local pid

        name=$(basename "$file" .pid)
        pid=$(cat "$file")

        if kill -0 "$pid" 2>/dev/null; then
            echo "$name : PID $pid [RUNNING]"
        else
            echo "$name : [STALE]"
            rm -f "$file"
        fi
    done

    [[ "$found" == 1 ]] || echo "No instances."
}

stop_instance() {
    local name="$1"
    local file="$RUN_DIR/$name.pid"

    if [[ ! -f "$file" ]]; then
        echo "Instance not found: $name"
        return 1
    fi

    local pid
    pid=$(cat "$file")

    if kill -0 "$pid" 2>/dev/null; then
        kill -TERM "$pid"
        echo "Stopping $name (PID $pid)"
    else
        echo "Instance already stopped."
        rm -f "$file"
    fi
}

stop_all() {
    for file in "$RUN_DIR"/*.pid; do
        [[ -f "$file" ]] || continue

        local name
        name=$(basename "$file" .pid)

        stop_instance "$name" || true
    done
}

# ==========================================
# Command dispatch
# ==========================================

case "${1:-}" in
    list)
        list_instances
        exit 0
        ;;

    stop)
        [[ $# -eq 2 ]] || {
            echo "Usage: ./qemu.sh stop NAME"
            exit 1
        }

        [[ "$2" =~ ^[a-zA-Z0-9_-]+$ ]] || {
            echo "Invalid instance name."
            exit 1
        }

        stop_instance "$2"
        exit $?
        ;;

    stop-all)
        stop_all
        exit 0
        ;;

    help|-h|--help|"")
        echo "Usage: ./qemu.sh {none|gui|net|disk|full} [options]"
        echo ""
        echo "Options:"
        echo "  --name NAME"
        echo "  --debug"
        echo "  --gdb-port PORT"
        echo "  --disk [FILE]"
        echo "  --net {user|server|client}"
        echo "  --host HOST"
        echo "  --port PORT"
        echo ""
        echo "Management:"
        echo "  list"
        echo "  stop NAME"
        echo "  stop-all"
        exit 0
        ;;
esac

# ==========================================
# Module selection
# ==========================================

MODE="$1"

case "$MODE" in
    none|gui|net|disk|full)
        ;;
    *)
        echo "Invalid module: $MODE"
        exit 1
        ;;
esac

shift

# ==========================================
# Default values
# ==========================================

NAME=""
DEBUG=0

DISK_FILE="$DEFAULT_DISK"
DISK_ENABLED=0

NET_MODE="user"
NET_PORT="$DEFAULT_NET_PORT"
NET_HOST="127.0.0.1"

GDB_PORT="$DEFAULT_GDB_PORT"

# Disk and network are inherent in their
# respective modules and in full.

if [[ "$MODE" == "disk" || "$MODE" == "full" ]]; then
    DISK_ENABLED=1
fi

# ==========================================
# Argument parsing
# ==========================================

while [[ $# -gt 0 ]]; do
    case "$1" in

        --name)
            [[ $# -ge 2 ]] || {
                echo "--name requires a value."
                exit 1
            }
            NAME="$2"
            shift 2
            ;;

        --debug)
            DEBUG=1
            shift
            ;;

        --gdb-port)
            [[ $# -ge 2 ]] || exit 1
            GDB_PORT="$2"
            shift 2
            ;;

        --disk)
            if [[ "$MODE" != "disk" && "$MODE" != "full" ]]; then
                echo "--disk is only available in disk/full."
                exit 1
            fi

            DISK_ENABLED=1

            if [[ $# -ge 2 && "$2" != --* ]]; then
                DISK_FILE="$2"
                shift 2
            else
                shift
            fi
            ;;

        --net)
            if [[ "$MODE" != "net" && "$MODE" != "full" ]]; then
                echo "--net is only available in net/full."
                exit 1
            fi

            [[ $# -ge 2 ]] || exit 1
            NET_MODE="$2"
            shift 2
            ;;

        --host)
            [[ $# -ge 2 ]] || exit 1
            NET_HOST="$2"
            shift 2
            ;;

        --port)
            [[ $# -ge 2 ]] || exit 1
            NET_PORT="$2"
            shift 2
            ;;

        *)
            echo "Unknown option: $1"
            exit 1
            ;;
    esac
done

# ==========================================
# Validation
# ==========================================

if [[ -z "$NAME" ]]; then
    NAME="${MODE}-$$"
fi

if [[ ! "$NAME" =~ ^[a-zA-Z0-9_-]+$ ]]; then
    echo "Invalid instance name."
    exit 1
fi

validate_port() {
    [[ "$1" =~ ^[0-9]+$ ]] &&
    (( 10#$1 >= 1 && 10#$1 <= 65535 ))
}

if [[ "$DEBUG" == 1 ]] && ! validate_port "$GDB_PORT"; then
    echo "Invalid GDB port."
    exit 1
fi

if [[ "$MODE" == "net" || "$MODE" == "full" ]]; then
    if ! validate_port "$NET_PORT"; then
        echo "Invalid network port."
        exit 1
    fi

    case "$NET_MODE" in
        user|server|client) ;;
        *)
            echo "Invalid network mode."
            exit 1
            ;;
    esac
fi

PIDFILE="$RUN_DIR/$NAME.pid"

if [[ -f "$PIDFILE" ]]; then
    OLD_PID=$(cat "$PIDFILE")

    if [[ "$OLD_PID" =~ ^[0-9]+$ ]] &&
       kill -0 "$OLD_PID" 2>/dev/null; then
        echo "Instance already exists: $NAME"
        exit 1
    fi

    rm -f "$PIDFILE"
fi

# ==========================================
# Base QEMU configuration
# ==========================================

ARGS=(
    -M "$MACHINE"
    -cpu "$CPU"
    -m "$RAM"
    -kernel "$KERNEL"
    -serial stdio
    -display none
    -monitor none
)

# ==========================================
# Module configuration
# ==========================================

case "$MODE" in

    none)
        # Serial only
        ;;

    gui)
        ARGS+=(
            -display sdl
            -vga none
            -device virtio-gpu-device,xres=640,yres=360,edid=on
            -device virtio-keyboard-device
        )
        ;;

    net)
        # Network configured below
        ;;

    disk)
        # Disk configured below
        ;;

    full)
        ARGS+=(
            -display sdl
            -vga none
            -device virtio-gpu-device,xres=640,yres=360,edid=on
            -device virtio-keyboard-device
        )
        ;;

esac

# ==========================================
# Disk configuration
# ==========================================

if [[ "$DISK_ENABLED" == 1 ]]; then

    if [[ ! -f "$DISK_FILE" ]]; then
        echo "Disk image not found: $DISK_FILE"
        exit 1
    fi

    ARGS+=(
        -drive if=none,file="$DISK_FILE",format=raw,id=hd0
        -device virtio-blk-device,drive=hd0
    )

fi

# ==========================================
# Network configuration
# ==========================================

if [[ "$MODE" == "net" || "$MODE" == "full" ]]; then

    case "$NET_MODE" in

        user)
            ARGS+=(
                -netdev user,id=net0
                -device virtio-net-device,netdev=net0
            )
            ;;

        server)
            ARGS+=(
                -netdev "socket,id=net0,listen=:$NET_PORT"
                -device "virtio-net-device,netdev=net0,mac=${MAC:-52:54:00:12:34:56}"
            )
            ;;

        client)
            ARGS+=(
                -netdev "socket,id=net0,connect=$NET_HOST:$NET_PORT"
                -device "virtio-net-device,netdev=net0,mac=${MAC:-52:54:00:12:34:57}"
            )
            ;;

    esac

    # 패킷 캡처
    ARGS+=(
        -object "filter-dump,id=f0,netdev=net0,file=net-$NAME.pcap"
    )

fi

# ==========================================
# Debug configuration
# ==========================================

if [[ "$DEBUG" == 1 ]]; then
    ARGS+=(
        -S
        -gdb "tcp::$GDB_PORT"
    )
fi

# ==========================================
# Launch
# ==========================================

echo "=========================================="
echo "Instance : $NAME"
echo "Module   : $MODE"
echo "Kernel   : $KERNEL"
echo "Disk     : $([[ "$DISK_ENABLED" == 1 ]] && echo "$DISK_FILE" || echo "OFF")"
echo "Network  : $([[ "$MODE" == "net" || "$MODE" == "full" ]] && echo "$NET_MODE" || echo "OFF")"
echo "Debug    : $DEBUG"
echo "=========================================="

# Run in foreground.
# PID is stored separately for each instance.

"$QEMU" "${ARGS[@]}" <&0 &
QEMU_PID=$!

echo "$QEMU_PID" > "$PIDFILE"

wait "$QEMU_PID"
STATUS=$?

rm -f "$PIDFILE"

exit "$STATUS"

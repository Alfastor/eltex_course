#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_PORT=45454

if (( $# > 1 )); then
    echo "Использование: $0 [порт]"
    exit 1
fi

PORT="${1:-$DEFAULT_PORT}"
if [[ ! "$PORT" =~ ^[0-9]{1,5}$ ]] || (( 10#$PORT < 1 || 10#$PORT > 65535 )); then
    echo "Ошибка: порт должен быть числом от 1 до 65535."
    exit 1
fi

if ! command -v make >/dev/null 2>&1; then
    echo "Ошибка: make не найден. Установите make и компилятор gcc."
    exit 1
fi

make -C "$PROJECT_DIR" all

SERVER_BIN="$PROJECT_DIR/chat_server"
CLIENT1_BIN="$PROJECT_DIR/user_test1/chat_client"
CLIENT2_BIN="$PROJECT_DIR/user_test2/chat_client"

for binary in "$SERVER_BIN" "$CLIENT1_BIN" "$CLIENT2_BIN"; do
    if [[ ! -x "$binary" ]]; then
        echo "Ошибка: исполняемый файл не найден: $binary"
        exit 1
    fi
done

if command -v ss >/dev/null 2>&1 && ss -H -ltn "sport = :$PORT" | grep -q .; then
    echo "Ошибка: TCP-порт $PORT уже занят. Выберите другой порт или остановите предыдущий сервер."
    exit 1
fi

TERMINAL_SCRIPT='cd -- "$1" || exit 1; shift; "$@"; result=$?; echo; echo "Процесс завершился с кодом $result."; read -r -p "Нажмите Enter, чтобы закрыть это окно..." _; exit "$result"'

launch_terminal() {
    local title="$1"
    local working_dir="$2"
    shift 2

    if command -v mate-terminal >/dev/null 2>&1; then
        mate-terminal --title="$title" -- bash -lc "$TERMINAL_SCRIPT" _ "$working_dir" "$@" >/dev/null 2>&1 &
    elif command -v gnome-terminal >/dev/null 2>&1; then
        gnome-terminal --title="$title" -- bash -lc "$TERMINAL_SCRIPT" _ "$working_dir" "$@" >/dev/null 2>&1 &
    elif command -v xfce4-terminal >/dev/null 2>&1; then
        local command_line
        printf -v command_line '%q ' bash -lc "$TERMINAL_SCRIPT" _ "$working_dir" "$@"
        xfce4-terminal --title="$title" --command="$command_line" >/dev/null 2>&1 &
    elif command -v x-terminal-emulator >/dev/null 2>&1; then
        x-terminal-emulator -e bash -lc "$TERMINAL_SCRIPT" _ "$working_dir" "$@" >/dev/null 2>&1 &
    elif command -v xterm >/dev/null 2>&1; then
        xterm -T "$title" -e bash -lc "$TERMINAL_SCRIPT" _ "$working_dir" "$@" >/dev/null 2>&1 &
    else
        echo "Ошибка: не найден графический терминал (mate-terminal, gnome-terminal, xfce4-terminal или xterm)."
        echo "Установите один из них либо запустите сервер и клиентов вручную в трёх терминалах."
        return 1
    fi
}

echo "Запускаю сервер на порту $PORT..."
launch_terminal "TCP Chat Server :$PORT" "$PROJECT_DIR" "$SERVER_BIN" "$PORT"

SERVER_READY=0
if command -v ss >/dev/null 2>&1; then
    for _ in {1..30}; do
        if ss -H -ltn "sport = :$PORT" | grep -q .; then
            SERVER_READY=1
            break
        fi
        sleep 0.2
    done
else
    sleep 1
    SERVER_READY=1
fi

if (( SERVER_READY == 0 )); then
    echo "Сервер не начал прослушивать порт $PORT. Проверьте сообщение в окне сервера."
    exit 1
fi

echo "Запускаю двух клиентов в отдельных рабочих каталогах..."
launch_terminal "TCP Chat Client Alice" "$PROJECT_DIR/user_test1" "$CLIENT1_BIN" "Alice" "127.0.0.1" "$PORT"
launch_terminal "TCP Chat Client Bob" "$PROJECT_DIR/user_test2" "$CLIENT2_BIN" "Bob" "127.0.0.1" "$PORT"

echo
echo "Готово. Открыты три окна: сервер, Alice (user_test1) и Bob (user_test2)."
echo "Для выхода используйте /quit в окне клиента. Сервер остановите сочетанием Ctrl+C в его окне."
echo "Полученные файлы будут сохраняться отдельно в user_test1 и user_test2."

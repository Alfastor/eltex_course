# Обмен данными между Kernel space и User space через Netlink

## Назначение

Модуль ядра Linux и пользовательская программа обмениваются текстовыми сообщениями через Netlink-сокет. Пользовательская программа отправляет сообщение ядру, а модуль возвращает ответ с полученным текстом.

Основные возможности:
- Приём сообщений от пользовательской программы.
- Отправка ответных сообщений из ядра в User space.
- Проверка типа и размера Netlink-сообщения.
- Проверка ошибок создания сокета, отправки и получения сообщений.
- Использование протокола Netlink с номером 31.

## Структура проекта

```text
netlink-project/
├── netlink_kernel.c
├── netlink_user.c
├── Makefile
├── README.md
├── .gitignore
└── /images
```

## Компиляция

Перейти в каталог проекта и выполнить:

```bash
make
```

Команда собирает пользовательскую программу `netlink_user` и модуль ядра `netlink_kernel.ko` для текущего запущенного ядра.

Для очистки файлов сборки:

```bash
make clean
```

## Работа с программой

После сборки загрузить модуль:

```bash
sudo insmod netlink_kernel.ko
```

Отправить сообщение в интерактивном режиме:

```bash
./netlink_user
```

Или передать сообщение аргументом:

```bash
./netlink_user "Hello from userspace"
```

Ожидаемый ответ:

```text
Sent to kernel: Hello from userspace
Received from kernel: Kernel received: Hello from userspace
```

## Просмотр сообщений ядра

```bash
sudo dmesg | tail -n 30
```

## Выгрузка модуля

```bash
sudo rmmod netlink_kernel
```

## Демонстрация работы

![Картинка1](images/img1.png)
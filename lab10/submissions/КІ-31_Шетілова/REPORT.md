# ЛР 10. Шетілова, КІ-31

## 1. Середовище

- Хост: Ubuntu 26.04.1 LTS у WSL 2 на Windows, 4 ядра, 3,8 ГіБ RAM, процесор: Intel(R) Core(TM) i3-3120M CPU @ 2.50GHz
- Ядро хоста: 6.18.58.1-microsoft-standard-WSL2, gcc 15.2.0, glibc 2.43
- `/dev/kvm` у WSL є, але QEMU відповідає `Could not access KVM kernel module: No such device`, а в `/proc/cpuinfo` немає прапорців `vmx` і `svm` (`grep -c -E 'vmx|svm' /proc/cpuinfo` дає 0). Тому весь час QEMU працював у режимі **TCG**, порівняння з KVM у цій роботі немає
- Buildroot 2026.08.1 (`git describe`), каталог завантажень `~/br-dl`, збирання лише в `~/` (`~/br-stock` і `~/br-lab10`)
- Зовнішній тулчейн: Bootlin x86-64 glibc stable 2025.08-1 (gcc 14.3.0)
- Ядро образу: 6.18.7 із суфіксом `-lab10`

## 2. Автотести

`lab10-test.py` спочатку дав 8/10 із двома збоями. `t_output_cross` не пройшов, бо фіналізація Buildroot виконує `strip` і прибирає з бінарника секцію `.comment`, а тест шукає в ній слово `Buildroot`. Я додала в defconfig `BR2_STRIP_EXCLUDE_FILES="lab10-sysinfo"` і перезібрала пакет. `t_boot` впав, бо після додавання мене в групу `kvm` скрипт `start-qemu.sh` почав вмикати `-enable-kvm`, а віртуалізації в WSL немає (див. розділ 1). Я вийшла з групи й перезапустила WSL, тест перейшов у TCG.

Результат: **17/17**.

```
OK   t_tree
OK   t_defconfig
OK   t_fragment
OK   t_packages
OK   t_overlay
OK   t_check_package
OK   t_output_config
OK   t_output_cross
OK   t_output_module
OK   t_boot
OK   t_kernel
OK   t_module_autoload
OK   t_module_cycle
OK   t_sysinfo
OK   t_boot_script
OK   t_ssh
OK   t_poweroff

accel        TCG
login_s      7.52
init_s       3.49
s99_s        5.89
release      6.18.7-lab10
procs        57
mem_total    234
rootfs_used  8.90
sizes        {'bzImage': 6616064, 'rootfs.ext2': 62914560}
```

## 3. Вимірювання

### 3.1. Дві збірки

| Показник | br-stock | br-lab10 |
| --- | --- | --- |
| Час першого `make` (`real`) | 197 хв 13 с | 81 хв 1 с |
| Елементів у `build/` | 73 | 61 |
| З них `host-*` | 53 | 39 |
| `du -sh target` | 6,1 МБ | 9,4 МБ |
| `bzImage` | 6 644 736 байтів | 6 616 064 байти |
| `rootfs.ext2` | 62 914 560 байтів (60 МіБ) | 62 914 560 байтів (60 МіБ) |

### 3.2. Завантаження в TCG

Режиму KVM немає, тому подано лише TCG: три запуски й медіана.

| Запуск | login_s | init_s | s99_s |
| --- | --- | --- | --- |
| 1 | 7,32 | 3,48 | 5,92 |
| 2 | 7,29 | 3,14 | 5,66 |
| 3 | 6,95 | 3,34 | 5,66 |
| **Медіана** | **7,29** | **3,34** | **5,66** |

### 3.3. Склад образу

| Показник | Значення |
| --- | --- |
| Три найбільші пакети (`graph-size`) | toolchain-external-bootlin 80,1% (7 530 869 байтів), busybox 8,7% (816 307), dropbear 4,5% (422 746) |
| BusyBox / Dropbear / lab10-sysinfo | 805 456 / 421 392 / 16 992 байти |
| Записів у `legal-info/manifest.csv` | 7 |
| Компонентів SBOM | 49 |

## 4. Відповіді на питання

### 1. Що зібрав Buildroot

У стандартному `qemu_x86_64_defconfig` 18 рядків, а в розгорнутому `.config` 5311. У git зберігають defconfig, бо він містить лише те, що відрізняється від типових значень, і з нього `make ..._defconfig` будь-коли відтворює повний `.config`. Повний файл довгий, залежить від версії Buildroot і засмічує історію змінами, яких людина не робила.

Тулчейн у `br-stock` — gcc 15.3.0 (Buildroot 2026.08.1), а `-print-sysroot` повернув `/home/anya/br-stock/host/x86_64-buildroot-linux-gnu/sysroot`. У `staging` (це посилання на sysroot) лежать заголовки та бібліотеки, потрібні компілятору, щоб збирати програми для цілі. У `target/usr/include` порожньо: на пристрої нічого не компілюють, і заголовки лише витрачали б місце.

`/bin/ls` у гості — символічне посилання на `busybox`. Один виконуваний файл (ELF PIE, динамічно зв'язаний, 805 456 байтів) реалізує сотні команд і вибирає потрібну за іменем, з яким його запустили. Це економить місце порівняно з окремим файлом для кожної утиліти.

### 2. Куди йде час збирання

За `build/build-time.log` найдовше збиралися (час у секундах: сума всіх кроків пакета): `host-gcc-initial` 2093,73, `host-cmake` 2067,87, `host-gcc-final` 2044,28, `linux` 1202,56 і `glibc` 1122,88.

Тулчейн (`host-gcc-initial` + `host-gcc-final` + `host-binutils` 215,47 + `glibc`) забрав 5476,37 с. Це 47,3% суми часу всіх пакетів (11 587,16 с), а разом із `host-qemu` (791,29 с) — 6267,66 с, або 54,1%. Для самого пристрою не потрібні `host-gcc-*`, `host-binutils`, `host-qemu` і `host-cmake`: це інструменти машини збирання, у `target/` вони не потрапляють. Потрібні `linux` і `glibc`, бо ядро й libc працюють на пристрої.

### 3. Зовнішній тулчейн і час збирання

`br-lab10` зібрався за 81 хв 1 с, а `br-stock` за 197 хв 13 с, тобто у 2,4 раза швидше (економія близько 116 хв). Обидва числа — рядок `real` команди `time make`.

У `br-stock` 53 пакети `host-*`, у `br-lab10` 39, тобто на 14 менше. Бракує: `host-binutils`, `host-gcc-initial`, `host-gcc-final`, `host-gmp`, `host-mpfr`, `host-mpc` (власний тулчейн і його бібліотеки); `host-qemu`, `host-libglib2`, `host-pcre2`, `host-pixman`, `host-slirp`, `host-dtc` (host QEMU, який я вимкнула) і `host-gawk`, `host-python-distlib`. Нових `host-*` пакетів у другій збірці немає.

Змінити тулчейн в уже зібраному каталозі «на ходу» не можна: усі пакети вже скомпільовані тим компілятором і злінковані з його libc і заголовками, а Buildroot не відстежує зміну тулчейна як причину перезбирання. Старі об'єкти лишилися б несумісними з новими, тому потрібен `make clean all`.

### 4. Фрагмент конфігурації ядра

Фрагмент містить `CONFIG_LOCALVERSION="-lab10"`, `# CONFIG_LOCALVERSION_AUTO is not set`, `CONFIG_IKCONFIG=y`, `CONFIG_IKCONFIG_PROC=y` і `CONFIG_PRINTK_TIME=y`. Перша опція додає суфікс до версії ядра. Другу вимкнено, щоб ядро не дописувало до версії `+` або хеш коміту, коли сирці лежать у git-репозиторії: тоді `uname -r` не збігався б з очікуваним `6.18.7-lab10`. IKCONFIG вбудовує конфігурацію в ядро, а IKCONFIG_PROC віддає її через `/proc/config.gz`. PRINTK_TIME ставить мітку часу перед кожним рядком `dmesg`.

У гості: `uname -r` — `6.18.7-lab10`, `zcat /proc/config.gz | grep -c '=y'` — 1044, а `dmesg` починається з `[    0.000000]`. У зібраному `build/linux-6.18.7/.config` 3756 рядків, у базовому `board/qemu/x86_64/linux.config` 53, а у фрагменті 13 (разом із коментарями).

При переході на нову версію ядра Buildroot візьме оновлену базову конфігурацію й знову накладе на неї ці кілька рядків. Повна скопійована конфігурація застаріла б: у ній не було б нових опцій і змінених значень за замовчуванням.

### 5. Крос-компільований lab10-sysinfo

`readelf -p .comment` для бінарника з `target/usr/bin/lab10-sysinfo` показує `GCC: (Buildroot 2021.11-18033-g83947c7bb6) 14.3.0`, а для зібраного на хості — `GCC: (Ubuntu 15.2.0-16ubuntu1) 15.2.0`. Вони різні, бо перший зібрав крос-компілятор з Bootlin, а другий системний gcc.

У гості програма друкує `libc: glibc 2.41`, а на хості `glibc 2.43`. Бінарник пакета лінкується з бібліотекою sysroot, а хостовий з бібліотекою мого WSL. Якби я скопіювала хостовий файл у overlay замість рецепта, він міг би потребувати символів, яких немає в glibc 2.41, і не запустився б, а `t_output_cross` його б не прийняв (у `.comment` немає слова Buildroot). Крім того, образ перестав би відтворюватися з рецептів.

### 6. Чому `make` не бачить змін у локальному пакеті

Для локального пакета (`_SITE_METHOD = local`) Buildroot копіює код у `build/lab10-sysinfo-1.0/` лише при першому проході і ставить позначки `.stamp_*` на кожен виконаний крок. Коли я змінюю `.c` у `src/`, позначки лишаються, тому звичайний `make` вважає всі кроки зробленими.

`make lab10-sysinfo-rebuild all`: `lab10-sysinfo-rebuild` стирає позначки кроків збирання й встановлення, тож пакет збирається й копіюється в `target/` заново. `all` потім прогоняє решту: фіналізацію `target/` (overlay) і створення образів. Без `all` нова програма лежала б у `target/`, але `images/rootfs.ext2` лишився б старим, і QEMU запустив би стару версію.

### 7. Модуль ядра

`modinfo` показує `vermagic: 6.18.7-lab10 SMP preempt mod_unload`. Рядок складається з версії ядра, на яке модуль зібрано, і опцій конфігурації, що впливають на бінарний інтерфейс: SMP, тип витіснення (`preempt`) і підтримка вивантаження модулів. Додатково `retpoline: Y`. Усередині ядра немає стабільного бінарного інтерфейсу, тому ядро порівнює цей рядок із власним і відмовляється завантажувати модуль з іншим: розміщення структур і семантика функцій можуть відрізнятися.

Модуль лежить у `lib/modules/6.18.7-lab10/updates/lab10_hello.ko`, бо це зовнішній модуль, а каталог `kernel/` займають модулі з дерева ядра. У `modules.dep` є рядок `updates/lab10_hello.ko:` (залежностей немає). Автозавантаження спрацювало з `greeting=Shetilova`, і `lab10-sysinfo -m lab10_hello` повернув код 0. Після `rmmod` у `dmesg` було `bye, Shetilova after 23644 ms`, а після ручного `modprobe lab10_hello greeting=test` параметр у `/sys/module/lab10_hello/parameters/greeting` став `test`, і наприкінці `bye, test after 160 ms`.

### 8. Зміна CONFIG_LOCALVERSION без перезбирання модуля

Після `make linux-rebuild all` ядро отримає новий реліз (наприклад `6.18.7-lab10b`), а `lab10_hello.ko` залишиться в `/lib/modules/6.18.7-lab10/updates/` зі старим vermagic. `modprobe` шукає модулі у `/lib/modules/<реліз працюючого ядра>/`, тож не знайде його. Пакет модуля Buildroot не вважає застарілим: його `.stamp`-файли не залежать від конфігурації ядра.

Треба було виконати `make linux-rebuild lab10-hello-dirclean all`. Звідси висновок: Buildroot відстежує виконані кроки пакетів, але не ставить залежностей між зібраними пакетами за конфігурацією. Перезбирати залежні пакети мусить людина.

### 9. SSH після перезбирання образу

Спочатку ssh показав fingerprint ED25519 `SHA256:WPuG70YYb2A/kp82y6sIfTUVzYw56NS+iVHk885IVBI` (збігається з `ssh-keyscan`). Після `poweroff`, `make` і нового запуску він відповів `WARNING: REMOTE HOST IDENTIFICATION HAS CHANGED!` і `Host key verification failed`, бо ключ хоста гостя став `SHA256:G86Tw2BYcyWr+H3b5XjqqRYD+d6Q/dllHPQQAZJmB2o`, а клієнт зберіг старий у `~/.ssh/known_hosts`. Я виконала `ssh-keygen -R '[127.0.0.1]:10022'`, і підключення пройшло після підтвердження нового ключа (`yes`).

Ключа хоста в overlay немає, тому Dropbear створює його сам під час запуску, і кожен новий образ отримує новий ключ. Якщо покласти один приватний ключ хоста в overlay для всієї партії, будь-хто, хто дістане його з одного пристрою (чи з образу), зможе видати себе за кожен інший. Якщо ж вимкнути перевірку ключів назавжди (`StrictHostKeyChecking no`), клієнт перестане помічати підміну сервера й атаку посередника.

У `authorized_keys` лежить лише публічний ключ (`SHA256:l9QKHwkLV+1N8iU2Uh+6EES0IBVh8yctcliodUvUreI`). `scp` без `-O` не спрацював: `/usr/libexec/sftp-server: not found`, бо в мінімальному образі немає sftp-сервера. Старий протокол `scp -O -P 10022 /etc/hostname root@127.0.0.1:/tmp/` пройшов, а `cat /tmp/hostname` у гості дав `DESKTOP-NE2004O`.

### 10. Час, місце, завантаження, ліцензії

Найбільше часу збирання у `br-stock` забрав тулчейн (`host-gcc-initial`, `host-gcc-final`, `glibc`) разом із `host-cmake`. Найбільше місця в образі займає `toolchain-external-bootlin` (80,1%), тобто бібліотеки glibc, далі `busybox` (8,7%) і `dropbear` (4,5%).

Завантаження виміряно лише в TCG: `init_s` (мітка `dmesg` у рядку `Run /sbin/init`, тобто робота ядра) 3,34 с, `login_s` 7,29 с, а `s99_s` (`/proc/uptime` наприкінці `S99lab10`) 5,66 с. Це дані з різних джерел часу й різних запусків, тому віднімати їх для точної тривалості простору користувача не можна. Орієнтовно, ядро займає перші ~3,3 с, решта до кінця стартових скриптів припадає на простір користувача. Коефіцієнта KVM/TCG у мене немає: апаратної віртуалізації в WSL немає (розділ 1). TCG емулює інструкції гостя програмно, транслюючи їх у інструкції хоста, а KVM виконує код гостя прямо на процесорі, тому він мав би бути помітно швидшим.

У `legal-info/manifest.csv` 7 записів: GPL-2.0 (2), `unknown` (1), GPL-2.0 з bzip2-1.0.6 (1), LGPL-2.1+ (1) і набір MIT / BSD-2-Clause / Public domain / Unlicense / WTFPL (1). У SBOM 49 компонентів. `make legal-info` тричі повідомив `No hash found`, що не заважає збиранню, але означає неповноту звіту. Поширюючи пристрій з таким образом, потрібно зберегти тексти ліцензій і повідомлення про авторські права, а для GPL і LGPL надати відповідний вихідний код і свої зміни та дозволити користувачам замінити бібліотеку LGPL.

## 5. Зведена таблиця результатів

| Показник | Значення |
| --- | --- |
| Середовище | WSL 2, Ubuntu 26.04.1, Buildroot 2026.08.1, KVM немає (TCG) |
| lab10-test.py | 17/17 |
| Перше `make`: br-stock / br-lab10 | 197 хв 13 с / 81 хв 1 с |
| Елементів у `build/` (усього / `host-*`) | 73 / 53 і 61 / 39 |
| `bzImage` / `rootfs.ext2` | 6 616 064 / 62 914 560 байтів |
| `du -sh target` | 9,4 МБ |
| Три найбільші пакети (graph-size) | toolchain-external-bootlin 80,1%, busybox 8,7%, dropbear 4,5% |
| До login:, с (TCG, медіана) | 7,29 (KVM немає) |
| Run /sbin/init і S99lab10 (TCG, медіана) | 3,34 і 5,66 |
| Записів у legal-info / компонентів SBOM | 7 / 49 |

## 6. Фрагменти виводу

### 6.1. Модуль

```
filename:       /home/anya/br-lab10/target/lib/modules/6.18.7-lab10/updates/lab10_hello.ko
description:    LAB10: out-of-tree module packaged by Buildroot
author:         LAB10 student
license:        GPL
depends:
name:           lab10_hello
retpoline:      Y
vermagic:       6.18.7-lab10 SMP preempt mod_unload
parm:           greeting:Who to greet; see /sys/module/lab10_hello/parameters/greeting (charp)
```

### 6.2. Звіт lab10-sysinfo у гості (S99lab10)

```
lab10-sysinfo 1.0
host:    lab10-shetilova
kernel:  Linux 6.18.7-lab10 x86_64
libc:    glibc 2.41
uptime:  6.84 s
memory:  total 234 MiB, available 215 MiB
procs:   57
modules: 1 loaded, lab10_hello: yes
rootfs:  used 8.9 of 55.1 MiB
```

### 6.3. SSH до і після перезбирання

До перезбирання:

```
$ ssh -p 10022 root@127.0.0.1 'uname -r; cat /tmp/lab10-boot.txt'
ED25519 key fingerprint is: SHA256:WPuG70YYb2A/kp82y6sIfTUVzYw56NS+iVHk885IVBI
Warning: Permanently added '[127.0.0.1]:10022' (ED25519) to the list of known hosts.
6.18.7-lab10
6.80
```

Після перезбирання:

```
@    WARNING: REMOTE HOST IDENTIFICATION HAS CHANGED!     @
The fingerprint for the ED25519 key sent by the remote host is
SHA256:G86Tw2BYcyWr+H3b5XjqqRYD+d6Q/dllHPQQAZJmB2o.
Host key verification failed.

$ ssh-keygen -R '[127.0.0.1]:10022'
$ ssh -p 10022 root@127.0.0.1 'uname -r; cat /tmp/lab10-boot.txt'
6.18.7-lab10
6.91
```

### 6.4. Бінарники й scp

```
$ readelf -p .comment target/usr/bin/lab10-sysinfo
  [     0]  GCC: (Buildroot 2021.11-18033-g83947c7bb6) 14.3.0
$ readelf -p .comment lab10-sysinfo      # зібраний на хості
  [     0]  GCC: (Ubuntu 15.2.0-16ubuntu1) 15.2.0

$ scp -P 10022 /etc/hostname root@127.0.0.1:/tmp/
sh: line 0: /usr/libexec/sftp-server: not found
scp: Connection closed
$ scp -O -P 10022 /etc/hostname root@127.0.0.1:/tmp/
hostname                                  100%   16     1.4KB/s   00:00
```

## 7. Висновки

Я зібрала Buildroot двічі: зі своїм тулчейном і з готовим тулчейном Bootlin, і побачила, що перший витрачає на gcc, binutils і glibc майже половину часу (47,3%). Власну систему я описала в зовнішньому дереві: defconfig, фрагмент ядра, overlay і два пакети, не змінивши жодного файла в Buildroot. Програма `lab10-sysinfo` зібрана крос-компілятором, модуль `lab10_hello` зібрано проти ядра образу, він завантажується під час старту й приймає параметр. Усі 17 тестів пройшли, система запускається в QEMU і приймає SSH. Через відсутність віртуалізації в моєму WSL я виміряла завантаження лише в TCG і не змогла порівняти його з KVM.

Для справжнього пристрою з 32 МБ флеш-пам'яті цей образ завеликий: `rootfs.ext2` має 60 МіБ, а `target/` займає 9,4 МБ, з яких 80% — бібліотеки glibc. Я б замінила glibc на musl або uClibc-ng, залишила б у BusyBox лише потрібні утиліти, вимкнула непотрібні драйвери й опції ядра (`bzImage` зараз ≈ 6,6 МБ), а замість ext2 узяла б стиснену файлову систему, наприклад SquashFS із невеликим шаром для даних. Оновлення я б доставляла як цілий підписаний образ системи, який пристрій перевіряє перед записом, з двома розділами (A/B), щоб після невдалого оновлення можна було повернутися до попередньої робочої версії.

## 8. Використання ШІ

Під час цієї роботи я користувалася асистентом Claude (Anthropic, чат на claude.ai) 14 і 15 грудня 2026 року.

**Що зробив асистент:**
- пояснив умову й порядок частин роботи;
- написав код для TODO 2–6 (`linux.fragment`, рецепти `lab10-sysinfo` і `lab10-hello`, функції `count_processes` і `scan_modules`, рядок автозавантаження модуля);
- підготував послідовність команд для збірки, вимірювань, експериментів з SSH.

**Що зробила я:**
- виконала всі команди у WSL 2: клонувала Buildroot, зібрала `br-stock` і `br-lab10`, налаштувала `menuconfig`, запустила образ, перевірила модуль, SSH і SCP;
- виправила збої `t_output_cross` і `t_boot`, знайшовши причину в `readelf` і `console.log`;
- закомітила результати в гілку `lab10-shetilova`.

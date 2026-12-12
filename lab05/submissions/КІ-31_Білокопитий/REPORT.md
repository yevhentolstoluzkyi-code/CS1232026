# ЛР 5. Білокопитий, КІ-31

**Процеси: життєвий цикл, демонізація, віртуальна пам'ять і нелокальні стрибки**

## Середовище

| Параметр | Значення |
|---|---|
| Система | Ubuntu 24.04.5 LTS (x86_64), віртуальна машина Linux, не WSL |
| Ядро (`uname -r`) | 6.18.44 |
| Процесор, `nproc` | Intel Xeon Processor @ 2.10GHz, 2 |
| gcc / clang / valgrind | 13.3.0 / 18.1.3 / 3.22.0 |
| `transparent_hugepage/enabled` | `always [madvise] never` |

## Вивід `lab05-test.py`

```
OK   t_exit_code
OK   t_argv
OK   t_env
OK   t_path_search
OK   t_not_found
OK   t_not_executable
OK   t_signal
OK   t_output
OK   t_chdir
OK   t_no_fd_leak
OK   t_log
OK   t_stdio_once
OK   t_daemon
OK   t_daemon_fail
OK   t_calc
OK   t_calc_deep
OK   t_calc_leak

17/17
$ cp launch.c Makefile selfinfo calc /tmp/tmp.pnZVIoyIzc/; cd /tmp/tmp.pnZVIoyIzc && sed -i 's/pipe2(pfd, O_CLOEXEC)/pipe2(pfd, 0)/' launch.c && make -s launch && python3 /home/claude/repo/tools/lab05-test.py . | grep -E 'FAIL|/'
FAIL t_no_fd_leak: дитина успадкувала зайві дескриптори: {'5': 'pipe:[15424]'}
FAIL t_daemon: launch -d чекав на демона 2.0 с — має повертатися одразу
15/17

$ cd /tmp/tmp.pnZVIoyIzc && cp /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/launch.c . && sed -i 's/O_APPEND | O_CLOEXEC/O_APPEND/' launch.c && make -s launch && python3 /home/claude/repo/tools/lab05-test.py . | grep -E 'FAIL|/'
FAIL t_no_fd_leak: дитина успадкувала зайві дескриптори: {'3': '/tmp/lab05-1p98v5u2/leak.log'}
16/17

========== Питання 5 ==========

$ ./launch ./selfinfo -k 9 >/dev/null; echo $?
launch: ./selfinfo: killed by signal 9 (Killed)
137

$ bash -c './selfinfo -k 9 >/dev/null'; echo $?
bash: line 1:  4534 Killed                  ./selfinfo -k 9 > /dev/null
137

$ ./launch sh -c 'exit 256'; echo $?
0

========== Частина 3: демон (питання 6) ==========

$ rm -f d.pid d.out run.log; ./launch -d -p d.pid -o "$PWD/d.out" -l run.log -- "$PWD/selfinfo" -s 5; sleep 0.5; cat d.pid; grep -E "^(pid|ppid|pgid|sid|ctty|cwd|umask|fd)" d.out; ps -o pid,ppid,pgid,sid,tty,stat,cmd -p "$(cat d.pid)"; ps -o pid,comm -p "$(grep ^ppid d.out | cut -d" " -f2)"; kill "$(cat d.pid)"; cat run.log
4542
pid 4542
ppid 1
pgid 4541
sid 4541
ctty none
cwd /
umask 0022
fd 0 /dev/null
fd 1 /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/d.out
fd 2 /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/d.out
  PID  PPID  PGID   SID TT       STAT CMD
 4542     1  4541  4541 ?        S    /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/selfinfo -s 5
  PID COMMAND
    1 process_api
daemon pid=4542 cmd=/home/claude/repo/lab05/submissions/КІ-31_Білокопитий/selfinfo

========== Частина 4: forkcost (двічі) ==========

$ free -m
               total        used        free      shared  buff/cache   available
Mem:            8023         482        6825          15        1023        7541
Swap:              0           0           0

$ ./forkcost -r 7 0 64 256 1024
   MiB    fork_ms   flt_idle  flt_write   spawn_ms
     0      0.078         12         12      0.109
    64      0.627         12      16396      0.143
   256      2.073         12      65548      0.287
  1024      9.319         12     262156      0.324

$ ./forkcost -r 7 0 64 256 1024
   MiB    fork_ms   flt_idle  flt_write   spawn_ms
     0      0.087         12         12      0.165
    64      0.543         12      16396      0.230
   256      2.060         12      65548      0.150
  1024      8.385         12     262156      0.157

========== Частина 5: calc ДО виправлення (стартовий calc.c) ==========

$ printf '1+2\n2*(3+4)\n1/0\n5-\n10/3\n(1\n7\n' > in.txt; cp ../../starter/calc.c ../../starter/Makefile /tmp/tmp.pnZVIoyIzc/ && cd /tmp/tmp.pnZVIoyIzc && make calc-variants 2>&1 | grep -E 'clobbered' ; for b in calc-gcc-O0 calc-gcc-O2 calc-clang-O2; do echo -n "$b: "; ./$b < /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/in.txt | tail -1; done; valgrind --leak-check=full ./calc-gcc-O0 < /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/in.txt 2>&1 >/dev/null | grep -E 'lost|ERROR'; printf '(-9223372036854775807-1)/-1\n' | ./calc-gcc-O2; echo "код $?"
calc.c:106:9: warning: variable ‘lines’ might be clobbered by ‘longjmp’ or ‘vfork’ [-Wclobbered]
calc.c:106:20: warning: variable ‘errors’ might be clobbered by ‘longjmp’ or ‘vfork’ [-Wclobbered]
calc-gcc-O0: lines=7 errors=3
calc-gcc-O2: lines=7 errors=1
calc-clang-O2: lines=1 errors=1
==4707== 10 bytes in 3 blocks are definitely lost in loss record 1 of 1
==4707==    definitely lost: 10 bytes in 3 blocks
==4707==    indirectly lost: 0 bytes in 0 blocks
==4707==      possibly lost: 0 bytes in 0 blocks
==4707== ERROR SUMMARY: 1 errors from 1 contexts (suppressed: 0 from 0)
bash: line 1:  4709 Done                    printf '(-9223372036854775807-1)/-1\n'
      4710 Floating point exception| ./calc-gcc-O2
код 136

========== Частина 5: calc ПІСЛЯ ==========

$ make calc-variants 2>&1 | grep -c warning; for b in calc-gcc-O0 calc-gcc-O2 calc-clang-O2; do echo -n "$b: "; ./$b < in.txt | tail -1; done
0
calc-gcc-O0: lines=7 errors=3
calc-gcc-O2: lines=7 errors=3
calc-clang-O2: lines=7 errors=3

$ valgrind --leak-check=full ./calc < in.txt 2>&1 >/dev/null | grep -E "lost|no leaks|ERROR"
==4734== All heap blocks were freed -- no leaks are possible
==4734== ERROR SUMMARY: 0 errors from 0 contexts (suppressed: 0 from 0)

$ printf '9223372036854775807+1\n-9223372036854775807-1\n(-9223372036854775807-1)/-1\n' | ./calc
error: overflow
-9223372036854775808
error: overflow
lines=3 errors=2

Готово: усе записано в /home/claude/repo/lab05/submissions/КІ-31_Білокопитий/measure.log
```

## Що зроблено в коді

| Файл | Зміна |
|---|---|
| `selfinfo.c` | TODO 1 — `region_of`: рядок `/proc/self/maps` розбирається `sscanf("%lx-%lx %7s %*s %*s %*s %n")`; діапазон напіввідкритий `[lo, hi)`; назва — залишок рядка після `%n` або `anon`. |
| `launch.c` | TODO 2a — `child_setup_and_exec`: `chdir` → `unsetenv`/`putenv` → `open(…O_CLOEXEC)` + `dup2` → `execvp`; кожна помилка йде через `child_fail` (лише `write` і `_exit`). |
| `launch.c` | TODO 2b — `run_foreground`: `pipe2(O_CLOEXEC)`, `fflush(NULL)`, `fork`, звіт дитини з каналу, `waitpid` з повтором при `EINTR`, розбір `WIFEXITED`/`WIFSIGNALED`, коди 127/126/1/128+N. |
| `launch.c` | TODO 3 — `run_daemon`: `fork` → `setsid` → `fork` (проміжний `_exit(0)`) → онук пише `ST_PID` → `umask(022)` → `chdir("/")` → stdin з `/dev/null`, stdout/stderr у `-o` або `/dev/null` → `execvp`. Батько чекає на проміжний процес, читає PID, потім EOF або помилку; PID-файл пише лише після успішного `exec`. |
| `launch.c` | **Вада поза TODO**: журнал `-l` відкривався без `O_CLOEXEC` → дитина успадковувала його дескриптор. Додано `O_CLOEXEC`. |
| `forkcost.c` | TODO 4 — `one_fork`: час лише самого `fork()`; дитина пише по байту в кожну сторінку і виходить через `_exit(0)`; батько чекає через `wait4` (з повтором при `EINTR`) і бере `ru_minflt`. |
| `calc.c` | Вада 1: `lines`, `errors` стали `volatile`. Вада 2: `text` став `char *volatile` і звільняється в гілці після `longjmp`. TODO 5: `__builtin_add/sub/mul_overflow` у п'яти місцях; для ділення — окрема перевірка `LLONG_MIN / -1`. |

## Частина 1. Процес зсередини

**Питання 1.** Між двома звичайними запусками змінюються **всі** адреси: `main`, `data`, `bss` (програма зібрана як PIE і щоразу завантажується за іншою базою), `heap` (до початку купи ядро додає випадковий зсув від кінця `.bss`), `mmap` і `libc` (випадкова база області mmap), `stack`, `argv`, `environ` (випадкова вершина стека). Під `setarch -R` (вимкнено ASLR через `ADDR_NO_RANDOMIZE`) не змінюється **жодна** адреса: два запуски дають однакові числа.

```
# два звичайні запуски
addr main     0x55e7fdf34440  r-xp …/selfinfo
addr heap     0x55e809790900  rw-p [heap]
addr main     0x55fc1684f440  r-xp …/selfinfo
addr heap     0x55fc19a81900  rw-p [heap]
# два запуски під setarch -R
addr main     0x555555555440  r-xp …/selfinfo
addr heap     0x55555555a900  rw-p [heap]
addr main     0x555555555440  r-xp …/selfinfo
addr heap     0x55555555a900  rw-p [heap]
```

`malloc(64)` менший за поріг mmap (за замовчуванням 128 КіБ), тож блок вирізається з купи, яку `malloc` розширює через `brk`, і видно `[heap]`. `malloc(1 << 20)` = 1 МіБ ≥ порогу: такий блок `malloc` бере окремим анонімним `mmap`, і в цієї області немає назви, тому `anon`.

Рядки `argv[0]` і першої змінної оточення лежать у `[stack]`, бо їх туди кладе ядро: `execve` копіює рядки аргументів і оточення на верхівку нового стека, під ними масиви вказівників `argv`/`envp` і допоміжний вектор (auxv). Тільки після цього стартує `_start`.

`libc.so.6` у `/proc/self/maps` займає 5 рядків: `r--p` — початок ELF (заголовки, частина даних лише для читання), `r-xp` — код `.text`, `r--p` — `.rodata`, `r--p` — RELRO (`.got`, `.data.rel.ro`: після релокацій завантажувач робить `mprotect` і забирає запис), `rw-p` — `.data`/`.got.plt`, які можна змінювати. Окремі області потрібні тому, що права задаються на сторінку, а частини ELF мають різні права.

**Питання 2.** `dirfd(d)` — дескриптор самого каталогу `/proc/self/fd`, який `opendir` відкрив, щоб його читати. Без перевірки програма надрукувала б зайвий рядок `fd 3 /proc/<pid>/fd` (номер — найменший вільний), тобто показала б себе ж.

`./selfinfo 3< /etc/hostname` → `fd 3 /etc/hostname`. Цей дескриптор відкрив **shell**: перенаправлення `3<` він виконує в дочірньому процесі між `fork` і `exec` (`open` + `dup2` на 3), а `selfinfo` лише успадкував його через `execve`.

Дескриптори збираються **до** відкриття файлу звіту `-o`, бо мета — показати, що процес **отримав у спадок**. Якби спершу відкрити звіт, а за ним `/proc/self/stat` і `/proc/self/maps`, у списку з'явилися б власні дескриптори `selfinfo`, і вони заважали б, наприклад, тесту на витік дескрипторів.

## Частина 2. launch

**Питання 3.** Фрагмент `trace.txt`:

```
4430  pipe2([3, 4], O_CLOEXEC)          = 0
4430  clone(child_stack=NULL, flags=CLONE_CHILD_CLEARTID|CLONE_CHILD_SETTID|SIGCHLD, child_tidptr=0x7f167741ea10) = 4431
4431  openat(AT_FDCWD, "out.txt", O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC, 0644) = 3
4431  dup2(3, 1)                        = 1
4431  execve("/usr/local/sbin/ls", ["ls"], 0x7ffffdbd2888 /* 10 vars */) = -1 ENOENT (No such file or directory)
4431  execve("/usr/local/bin/ls", ["ls"], 0x7ffffdbd2888 /* 10 vars */) = -1 ENOENT (No such file or directory)
4431  execve("/usr/sbin/ls", ["ls"], 0x7ffffdbd2888 /* 10 vars */) = -1 ENOENT (No such file or directory)
4431  execve("/usr/bin/ls", ["ls"], 0x7ffffdbd2888 /* 10 vars */) = 0
4430  wait4(4431,  <unfinished ...>
4430  <... wait4 resumed>[{WIFEXITED(s) && WEXITSTATUS(s) == 0}], 0, NULL) = 4431
```

* `fork` насправді виконано системним викликом **`clone`** з прапорцями `CLONE_CHILD_SETTID|CLONE_CHILD_CLEARTID|SIGCHLD`, без `CLONE_VM`, тобто з окремою копією адресного простору. Обгортка glibc `fork()` — це `clone`.
* Дитина викликала `execve` 4 рази. `execvp` перебирає каталоги з `PATH` по черзі й підставляє `каталог/ls`. У всіх каталогах до `/usr/bin` файлу немає, тому ядро повертає `ENOENT`, і `execvp` пробує наступний. Останній виклик (`/usr/bin/ls`) успішний і назад не повертається.
* `out.txt` отримав номер **3**, найменший вільний: 0, 1, 2 зайняті, а читальний кінець каналу (3) дитина закрила. `dup2(3, 1)` зробив дескриптор 1 копією 3, і `ls` пише у файл. Копія 1 прапорця `O_CLOEXEC` не має й переживає `exec`, а оригінал 3 з `O_CLOEXEC` ядро закриває під час `execve`.
* `printf` після `fork` не можна використовувати, бо він не async-signal-safe. У багатопотоковому батьку інший потік міг тримати замок `stdio` у момент `fork`, а в дитині цей замок лишається закритим назавжди, і `printf` зависне. До того ж буфер `stdout` скопійовано з батька, тож його вміст може надрукуватися вдруге. Тому дитина повідомляє про помилку структурою через канал (`write`) і виходить через `_exit`.

**Питання 4.** Вада поза TODO: у `main` журнал відкривався так: `open(o.log, O_WRONLY | O_CREAT | O_APPEND, 0644)`. Прапорця `O_CLOEXEC` не було, тому дескриптор журналу (номер 3) переживав `fork` і `exec`, і програма-дитина мала відкритий файл журналу `launch`. Тест `t_no_fd_leak` запускає `launch -l … -o … selfinfo` і дивиться на список `fd` у звіті: там з'являвся `fd 3 …/leak.log`. Виправлено додаванням `O_CLOEXEC` у цей `open`. Тепер кожен `open`/`pipe2`/`fopen` у `launch.c` має `O_CLOEXEC` (`"we"` у `fopen`).

Якщо тимчасово прибрати `O_CLOEXEC` з `pipe2` у `run_foreground`, падає `t_no_fd_leak`: дитина бачить зайвий `fd … pipe:[…]` (кінець каналу для запису). Решта тестів переднього плану проходить. Батько отримує EOF не після `exec`, а лише коли дитина завершиться, а для короткої програми різниці не видно.

```
FAIL t_no_fd_leak: дитина успадкувала зайві дескриптори: {'5': 'pipe:[15424]'}
FAIL t_daemon: launch -d чекав на демона 2.0 с — має повертатися одразу
15/17
```

Для порівняння: якщо повернути ваду (прибрати `O_CLOEXEC` з `open` журналу), падає лише `t_no_fd_leak` з `{'3': '…/leak.log'}`, 16/17.
З `launch -d` без цього прапорця гірше: кінець для запису живе в **демоні**, батько чекає EOF, поки демон не завершиться, і `launch -d` перестає повертатися одразу. Саме тому падає `t_daemon` («чекав на демона 2.0 с»).

**Питання 5.** `./launch ./selfinfo -k 9; echo $?` → `launch: ./selfinfo: killed by signal 9 (Killed)` і код **137**. `bash -c './selfinfo -k 9'; echo $?` → теж **137**. Код процесу — 8 біт, і числа «вбито сигналом» у ньому немає. За угодою shell (і `launch` її повторює) процес, убитий сигналом N, отримує код `128 + N`: 128 + 9 (SIGKILL) = 137.

`./launch sh -c 'exit 256'; echo $?` надрукує **0**. `exit(256)` передає ядру число 256, але в статус потрапляють лише молодші 8 біт (`WEXITSTATUS(s) = (s >> 8) & 0xff`), а 256 & 0xff = 0. Для `launch` дитина «завершилася успішно».

## Частина 3. Демон

**Питання 6.** Вивід:

```
  PID  PPID  PGID   SID TT       STAT CMD
 4542     1  4541  4541 ?        S    …/selfinfo -s 5
```

Колонки: `PID` — номер демона; `PPID` — батько; `PGID` — група процесів; `SID` — сесія; `TT` = `?` — керуючого термінала немає; `STAT` = `S` — спить у `sleep`, без `s` (не лідер сесії) і без `+` (не в групі переднього плану термінала); `CMD` — командний рядок.

`sid == pgid`, але `≠ pid`. На **кроці 2** проміжний процес викликав `setsid()` і став лідером нової сесії та нової групи: `SID = PGID = PID_проміжного`. На **кроці 3** онук успадкував і сесію, і групу, але має власний PID, тож він не лідер. Саме цього ми й хотіли: процес, що не лідер сесії, не може випадково отримати керуючий термінал, відкривши `/dev/tty*`.

Батько демона на моїй системі — **PID 1** (`ps -o pid,comm -p 1` → `process_api`: у цій віртуальній машині PID 1 — не `systemd`, а власний init середовища). Проміжний процес завершився, і сирота дістався б найближчому процесу-«збирачу» (subreaper, `PR_SET_CHILD_SUBREAPER`, наприклад `systemd --user`), але серед предків `launch` такого немає, тому його всиновив процес 1. Звіт демона це підтверджує: `ppid 1`, `pgid 4541`, `sid 4541`, `ctty none`, `cwd /`, `umask 0022`, `fd 0 /dev/null`, `fd 1` і `fd 2` — файл `d.out`.

`launch` чекає на проміжний процес (`waitpid`) з двох причин. По-перше, інакше той лишився б **зомбі** до завершення `launch`. По-друге, так батько знає, що другий `fork` справді відбувся.

Якщо закрити 0, 1, 2 і потім відкрити журнал, `open` поверне найменший вільний номер, тобто **0**. Наступні відкриті файли отримають 1 і 2. Будь-який `printf` чи `perror` з бібліотеки тоді писатиме в чужий файл (наприклад, у базу даних, що зайняла номер 1), а читання з stdin читатиме журнал. `/dev/null` на 0, 1, 2 гарантує, що ці номери зайняті безпечними об'єктами.

Без `O_CLOEXEC` на каналі (питання 4) `launch -d` **висів**, поки демон не завершився: кінець каналу для запису успадкував демон, і `read` у батька не отримував EOF після `exec`.

## Частина 4. Ціна fork і copy-on-write

Таблиця (медіани з `./forkcost -r 7 0 64 256 1024`, запуск 2; перший дав ті самі збої і близькі часи, напр. 9,32 мс для 1024 МіБ):

| МіБ | fork_ms | flt_idle | flt_write | spawn_ms | Сторінок у буфері |
|---|---|---|---|---|---|
| 0 | 0.087 | 12 | 12 | 0.165 | 0 |
| 64 | 0.543 | 12 | 16 396 | 0.230 | 16 384 |
| 256 | 2.060 | 12 | 65 548 | 0.150 | 65 536 |
| 1024 | 8.385 | 12 | 262 156 | 0.157 | 262 144 |

**Питання 7.** `fork_ms` росте **лінійно** з розміром пам'яті батька: ≈ 8,3 мс на ГіБ (= fork_ms(1024) − fork_ms(0)). `fork` не копіює сторінки, але копіює **таблиці сторінок**: для кожної з 262 144 сторінок гігабайта треба скопіювати запис PTE, позначити сторінку «лише читання» в обох процесах і збільшити її лічильник посилань. Ця робота пропорційна кількості сторінок.

`flt_write` ≈ кількість сторінок + сталий доданок ≈ `flt_idle` (65 536 + 12 = 65 548, 262 144 + 12 = 262 156). Перший запис у кожну спільну сторінку спричиняє один **minor fault**: ядро копіює одну сторінку (COW) і дає дитині приватну копію з правом запису. `flt_idle` (12 за будь-якого розміру) майже не залежить від розміру: дитина, яка одразу виходить, торкається лише кількох власних сторінок (стек, дані libc на шляху `_exit`), а буфер не чіпає, тож копіювати нічого.

Дитина виходить через `_exit`, а не `exit`, бо `exit` викликав би обробники `atexit` і злив би буфери `stdio`, скопійовані з батька. Те, що батько встиг покласти в буфер `stdout`, надрукувалося б удруге. До того ж `exit` знову доторкнувся б до сторінок і додав би збоїв.

`posix_spawn` у glibc працює через `clone(CLONE_VM | CLONE_VFORK)`: дитина тимчасово ділить адресний простір батька, таблиці сторінок не копіюються, а одразу виконується `exec` у новий, маленький образ. Тому його час (0,15–0,23 мс; окремі виміри до 0,3 мс — шум) від розміру не залежить.

У мене THP = `madvise`, а `forkcost` не викликає `madvise(MADV_HUGEPAGE)`, тож буфер лежить у звичайних 4-КіБ сторінках, і `flt_write` дорівнює кількості сторінок плюс сталий доданок. Збоїв не вдвічі більше, ніж сторінок: на x86-64 біт Accessed у PTE процесор ставить апаратно, тож перший запис дає рівно один COW-збій. (Якби THP було `always`, буфер лежав би у сторінках по 2 МіБ, `fork` копіював би в 512 разів менше записів і був би значно дешевшим.)

## Частина 5. Нелокальні стрибки

**Питання 8.** До виправлення:

| Збірка | lines | errors |
|---|---|---|
| gcc -O0 | 7 | 3 |
| gcc -O2 | 7 | 1 |
| clang -O2 | 1 | 1 |

`-O0` дає правильний результат, бо без оптимізації кожна локальна змінна живе **в пам'яті** (у кадрі `main`). `longjmp` пам'ять не відновлює, тож лічильники зберігають актуальні значення. З `-O2` компілятор тримає `lines`/`errors` у регістрах, які зберігає викликана функція (`rbx`, `r12`…). `setjmp` запам'ятав їх зі значенням 0, а `longjmp` повертає ці старі регістри, тож лічильник «відкочується». За стандартом (C17 7.13.2.1) значення таких не-`volatile` змінних після `longjmp` невизначене. GCC і Clang помиляються по-різному, бо по-різному розподіляють регістри. Наприклад, GCC тримав у регістрі лише `errors`, і після кожної помилки він ставав 0 + 1, а Clang тримав у регістрах обидва лічильники, тож `lines` відкотився до 0, а потім додалася лише остання сьома лінія.

`-Wclobbered` з'являється лише з оптимізацією, бо це попередження видає аналіз розподілу регістрів. З `-O0` змінні в регістрах не живуть, і нічого «зіпсувати» `longjmp` не може.

Правильне виправлення — `volatile`, бо стандарт гарантує, що `volatile` змінні після `longjmp` мають останнє записане значення. «Збирати з `-O0`» — не виправлення: код лишається некоректним за стандартом і працює випадково. Інший компілятор або інший рівень оптимізації зламає його знову, а збірка з `-O0` до того ж повільна.

**Питання 9.** До виправлення Valgrind: `10 bytes in 3 blocks are definitely lost`. Це три копії `strdup` для трьох рядків з помилкою: `"1/0"` (4 байти з `\0`), `"5-"` (3) і `"(1"` (3), разом 10 байтів у 3 блоках. Після `fail` стрибок оминав `free(text)` у кінці циклу, а на наступному рядку `text` перезаписувався новою копією.

Звільнення додано в гілку `if (setjmp(on_error) != 0) { … free(text); text = NULL; }`, тобто туди, куди приходить `longjmp`. Покажчик довелося оголосити як `char *volatile text`, бо **сам покажчик** змінюється між `setjmp` і `longjmp` (його присвоюють на кожному рядку), і саме його значення має пережити стрибок. `volatile char *text` зробив би `volatile` **символи**, на які він вказує, а сам покажчик компілятор і далі тримав би в регістрі, і після `longjmp` ми звільнили б старе значення або `NULL`.

До TODO 5 рядок `(-9223372036854775807-1)/-1` завершував `calc` сигналом **SIGFPE** (8, код 136). Результат `LLONG_MIN / -1 = 2⁶³` у `long long` не вміщується, і інструкція `idiv` на x86-64 у такому разі генерує виняток процесора #DE (divide error), той самий, що й для ділення на нуль. Ядро перетворює його на `SIGFPE` з кодом `FPE_INTDIV`.

## Зведена таблиця

| Показник | Значення |
|---|---|
| Процесор, nproc, ядро, версії gcc і clang | Xeon @ 2.10GHz, 2, 6.18.44, gcc 13.3.0, clang 18.1.3 |
| lab05-test.py | 17/17 |
| Батько демона (PID і назва) | 1, `process_api` |
| fork для 0 і 1024 МіБ, мс | 0.087 / 8.385 |
| Мс на гігабайт пам'яті батька | ≈ 8,3 |
| posix_spawn, мс | 0,15–0,23 |
| flt_write для 1024 МіБ / сторінок у буфері | 262 156 / 262 144 |
| calc до виправлення: gcc -O0 / gcc -O2 / clang -O2 | 7/3 / 7/1 / 1/1 |
| Valgrind до і після виправлення витоку | 10 bytes in 3 blocks / 0 |

## Висновки

* **Запуск програми з великого сервера.** `fork` коштує пропорційно пам'яті батька: процес на десятки гігабайтів витратив би на копіювання таблиць сторінок десятки мілісекунд на кожен запуск, і потім ще були б COW-збої. Для запуску дочірніх програм варто брати `posix_spawn` (або `vfork`+`exec`), де ціна від розміру не залежить. Усі дескриптори відкривати з `O_CLOEXEC`, а про помилку `exec` повідомляти каналом з `O_CLOEXEC`, як у `launch`.
* **Оформлення сервісу.** Класична демонізація (подвійний `fork`, `setsid`, `/dev/null`) потрібна лише там, де немає менеджера служб. Сучасний сервіс не демонізується: він працює на передньому плані, пише в stdout/stderr, а від'єднання від термінала, журнал, перезапуск, `umask` і каталог бере на себе systemd (`Type=simple` або `notify`).
* **longjmp.** Доречний лише в обмежених місцях: вихід з глибокої рекурсії парсера, обробка помилок у C-бібліотеках на кшталт libpng чи Lua, і завжди всередині одного модуля з `volatile` для змінених змінних і явним звільненням ресурсів у точці повернення. У коді з ресурсами в проміжних кадрах (файли, замки, пам'ять) і в C++ (деструктори не викличуться) краще повертати коди помилок.

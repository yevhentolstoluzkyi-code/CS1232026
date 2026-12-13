# ЛР 12. Сітнікова, КІ-31

## 1. Середовище виконання

- Система: Ubuntu 26.04 LTS у WSL 2 на Windows 11, архітектура x86-64. Ядро WSL: 6.18.33.2-microsoft-standard-WSL2.
- Процесор: Intel(R) Core(TM) i7-7700 CPU @ 3.60GHz, 4 ядра по 2 потоки, 8 логічних процесорів (`nproc` = 8).
- `/dev/kvm` є (`crw-rw---- root kvm`).
- Гість отримав 4 віртуальні процесори (`-smp 4`, не більше, ніж є в машині).
- Buildroot: 2026.08.1 (`git describe`).
- Ядро стенда: 6.18.7-lab12 (налагоджувальне, з lockdep).
- Режими запуску: спостереження вручну (розділи 4 і 5) я робила з KVM. Таблиці вимірювань (розділ 3) знято в режимі TCG (`--accel tcg --smp 4`), бо на KVM тест `t_threads` не проходить через час (пояснення в розділі 2). Усі числа в таблицях з одного режиму, тому вони узгоджені між собою.

## 2. Перевірка автоматичним тестом

Основний прогін (TCG, з `--bench`):

```
python3 ../../../tools/lab12-test.py . --output ~/br-lab12 --buildroot ~/buildroot --accel tcg --smp 4 --timeout 1800 --bench
```

```
OK   t_tree
OK   t_fragment
OK   t_sources
OK   t_check_package
OK   t_output_kernel
OK   t_output_files
OK   t_boot
OK   t_kernel
OK   t_threads
OK   t_count
OK   t_cfg
OK   t_clean_log
OK   t_unload
OK   t_bench
OK   t_transfer_ordered
OK   t_lockdep
OK   t_atomic_sleep
OK   t_hung_task
OK   t_poweroff

Виміряно:
  hostname             lab12-sitnikova
  release              6.18.7-lab12
  bzImage              8537088
  accel                TCG, -smp 4
  nproc                4
  kthreads             64
  count_lost_none      269551 з 400000
  count_ns_per_inc
    none                     72.2
    atomic                   90.8
    spin                     11842.3
    mutex                    17472.9
    percpu                   14.8
  cfg_bad_none         101
  cfg_ns_per_read
    none                     40.8
    spin                     4296.3
    rw                       2750.0
    rcu                      2746.7
  bench
    none/1                   9.1 нс, lost=0
    none/2                   32.1 нс, lost=163577
    none/4                   65.5 нс, lost=514134
    atomic/1                 34.4 нс, lost=0
    atomic/2                 52.0 нс, lost=0
    atomic/4                 93.0 нс, lost=0
    spin/1                   2364.1 нс, lost=0
    spin/2                   4293.2 нс, lost=0
    spin/4                   11728.0 нс, lost=0
    mutex/1                  3041.1 нс, lost=0
    mutex/2                  5647.4 нс, lost=0
    mutex/4                  18029.7 нс, lost=0
    percpu/1                 8.6 нс, lost=0
    percpu/2                 16.2 нс, lost=0
    percpu/4                 13.3 нс, lost=0
    cfg none/2               40.4 нс на читання, bad=265
    cfg spin/2               4374.9 нс на читання, bad=0
    cfg rw/2                 2731.4 нс на читання, bad=0
    cfg rcu/2                2714.5 нс на читання, bad=0
    spin/1 prove_locking=0   2023.4 нс
  lockdep_report       так
  tainted_after_bugs   4608
  hung_task_s          25
  hung_states          2 DW

19/19
```

Ще два таких самих прогони (TCG) теж дали 19/19. З них і з першого я взяла медіани для таблиць у розділі 3.

На KVM (`-smp 4`) тест давав 17/18. Виміряні величини з того прогону:

```
  accel                KVM, -smp 4
  kthreads             63
  count_lost_none      227380 з 400000
  count_ns_per_inc
    none                     4.7
    atomic                   72.0
    spin                     1130.5
    mutex                    1188.8
    percpu                   2.6
  cfg_bad_none         185
  cfg_ns_per_read
    none                     5.4
    spin                     497.4
    rw                       323.3
    rcu                      288.0
  hung_task_s          35
```

Не проходив `t_threads` («під час `count mutex 2` мало бути 2 потоки, а видно 0»). Код тут ні до чого: тест чекає 0,3 с, а потім дивиться `ps`, але на KVM експеримент `mutex` зі 100000 ітерацій триває близько 0,12 с (1189 нс × 100000), тому потоки вже закінчилися. Вручну я ці потоки бачила (розділ 4, питання 2), а в режимі TCG експеримент триває довше за 0,3 с, і тест проходить.

## 3. Вимірювання

Режим TCG, `-smp 4`, три прогони `lab12-test.py --bench`, у таблицях медіани.

### 3.1. Лічильник (count), нс на одне збільшення

|         Режим         | 1 потік | 2 потоки | 4 потоки (nproc) | втрачено, 2 потоки |
|----------------------:|--------:|---------:|-----------------:|-------------------:|
| none                  | 13,0    | 32,1     | 65,5             | 147561             |
|----------------------:|--------:|---------:|-----------------:|-------------------:|
| atomic                | 29,3    | 51,7     | 93,0             | 0                  |
|----------------------:|--------:|---------:|-----------------:|-------------------:|
| spin                  | 2242,6  | 3936,5   | 10542,5          | 0                  |
|----------------------:|--------:|---------:|-----------------:|-------------------:|
| mutex                 | 3041,1  | 4048,3   | 16688,1          | 0                  |
|----------------------:|--------:|---------:|-----------------:|-------------------:|
| percpu                | 8,6     | 14,2     | 13,3             | 0                  |
|----------------------:|--------:|---------:|-----------------:|-------------------:|
| spin, prove_locking=0 | 2023,4  | —        | —                | —                  |
|----------------------:|--------:|---------:|-----------------:|-------------------:|

### 3.2. Конфігурація (cfg), 2 читачі

| Режим | нс на читання | розірваних |
|------:|--------------:|-----------:|
| none  | 40,4          | 516        |
|------:|--------------:|-----------:|
| spin  | 4374,9        | 0          |
|------:|--------------:|-----------:|
| rw    | 2731,4        | 0          |
|------:|--------------:|-----------:|
| rcu   | 2714,5        | 0          |
|------:|--------------:|-----------:|

Розкид між прогонами великий там, де подія рідкісна: розірваних версій у `none` було 265, 516 і 1322. Час на читання з прогону в прогін змінюється на 9–30% (найменше для `rw`, найбільше для `none`).

### 3.3. Один і два читачі (ручні запуски на KVM, тривалість 2 с)

| Режим | 1 читач, нс | 2 читачі, нс | у скільки разів дорожче |
|------:|------------:|-------------:|------------------------:|
| none  | 5,1         | 6,1          | 1,2                     |
|------:|------------:|-------------:|------------------------:|
| spin  | 234,4       | 482,9        | 2,1                     |
|------:|------------:|-------------:|------------------------:|
| rw    | 255,5       | 326,3        | 1,3                     |
|------:|------------:|-------------:|------------------------:|
| rcu   | 233,1       | 238,5        | 1,0                     |
|------:|------------:|-------------:|------------------------:|

## 4. Відповіді на питання до звіту

### 4.1. Питання 1.

У системі 74 задачі, з них 64 — потоки ядра (`kthreadd` з PID 2 і 63 його нащадки). Серед них 37 `kworker`. По одному на кожен процесор є ще три групи: `migration`, `ksoftirqd` і `cpuhp` (по 4 потоки). Решта по одному: `rcu_preempt`, `rcu_tasks_*`, `rcu_exp_*`, `khungtaskd`, `kswapd0`, `kcompactd0`, `oom_reaper`, `kdevtmpfs`, `scsi_eh_0`, `scsi_eh_1`, `pool_workqueue_`, `irq/9-acpi`.

`cmdline` потоку ядра порожній (`cat /proc/2/cmdline | wc -c` дало 0), бо в потоку ядра немає простору користувача: `/proc/PID/cmdline` читає аргументи саме з пам'яті користувача.

У `.config` (3908 рядків) з'явилися опції, яких я у фрагмент не писала: `LOCKDEP`, `DEBUG_SPINLOCK`, `DEBUG_MUTEXES`, `DEBUG_LOCK_ALLOC`, `PROVE_RCU` і `DETECT_HUNG_TASK_BLOCKER`. Їх вмикають самі потрібні мені опції: `PROVE_LOCKING` тягне за собою lockdep, перевірки спін-блокувань, м'ютексів і RCU, а `DETECT_HUNG_TASK` вмикає свою допоміжну опцію.

`bzImage` став більший за ядро ЛР 11: 8 537 088 − 8 074 240 = 462 848 байтів (близько 452 КіБ).

Одразу після завантаження lockdep уже знає 828 класів блокувань і 4258 прямих залежностей між ними.

### 4.2. Питання 2.

З одним потоком у режимі `none` втрат немає (`lost=0`). З двома потоками три запуски дали `lost` = 80478, 80388 і 187562 з 400000, а з чотирма (`nproc`) загубилося 373677 з 800000.

З одним потоком збільшення виконує один процесор по черзі: «прочитати, додати, записати» не перетинається ні з чим. З кількома потоками два процесори можуть одночасно прочитати те саме число, обидва записати «число + 1», і одне збільшення зникає. Скільки разів так станеться, залежить від того, як збіглись по часу потоки, тому число щоразу інше.

Під час експерименту `count mutex 2 5000000` у `ps` було:

```
PID   PPID STAT COMMAND
  190     1 D    lab12
  192     2 RW   lab12/c0
  193     2 RW   lab12/c1
```

Потоки `lab12/c0` і `lab12/c1` мають батька 2 (`kthreadd`) і стан `RW` (R — працюють, W — потік ядра). Процес `lab12` у стані `D`: він записав команду в `/proc/lab12_sync` і сидить у `wait_for_completion`, чекаючи, поки останній потік скаже `complete`. Такий сон не переривається сигналами.

Після експерименту потоків `lab12/c*` не лишилось (`grep -c` дало 0).

### 4.3. Питання 3.

Стан `TASK_INTERRUPTIBLE` ставлять до повторної перевірки `kthread_should_stop()`, бо інакше можна пропустити пробудження. Нехай я перевірила прапорець, він ще не виставлений, а тоді `kthread_stop` виставляє прапорець і будить мене, а я лише після цього ставлю стан і викликаю `schedule()`: я засну, і нікого, хто мене розбудить, уже немає, а `kthread_stop` чекатиме вічно. Якщо стан поставлено до перевірки, то пробудження, що прийшло між перевіркою і `schedule()`, повертає задачу в стан `RUNNING`, і `schedule()` одразу повертається.

Якщо потік поверне керування з функції відразу після `complete`, його `task_struct` може бути звільнено раніше, ніж `kthread_stop` до неї дістанеться. Тому потік чекає в циклі, доки його не зупинять.

`run_threads` спершу створює всі потоки, а розбуджує окремим циклом, щоб усі стартували майже одночасно: тоді вимірюється справжня конкуренція, а не потоки, що працюють по черзі. Крім того, `kthread_bind` можна викликати лише для потоку, який ще не запускався, а якщо створення якогось потоку закінчиться помилкою, жоден потік ще не встиг нічого зробити.

Якщо забути `complete`, процес `lab12` вічно лишиться в стані `D`. Через 20 с (`hung_task_timeout_secs`) `khungtaskd` надрукує в `dmesg` повідомлення `INFO: task lab12 blocked for more than 20 seconds`, а вбити такий процес не можна.

### 4.4. Питання 4.

Без захисту (режим `none`) читачі побачили 1325 розірваних версій із 387 194 880 читань (1 читач) і 1774 з 650 459 136 (2 читачі). Це одна розірвана версія приблизно на 292 тисячі і на 367 тисяч читань. У тесті на TCG було 265, 1322 і 516.

Тест, який читає конфігурацію кілька тисяч разів, цієї помилки не помітить: розірвана версія трапляється раз на сотні тисяч читань, тож за 3000 читань вона з'явиться з імовірністю близько 1%. Письменник оновлює конфігурацію лише раз на кілька мілісекунд, і читач має потрапити саме в ці крихітні проміжки.

За 2 с письменник зробив 235–247 оновлень, тобто в середньому одне раз на 8,1–8,5 мс. `CONFIG_HZ=250`, отже тік триває 4 мс, і інтервал виходить приблизно два тіки. Роботу ставлять у чергу із затримкою в 1 тік, а на практиці виходить 2 тіки: ядро гарантує лише, що вона не спрацює раніше, ніж через тік. У трасуванні було видно запуски через 7,96 мс і 7,99 мс.

Роботу `cfg_writer_fn` щоразу виконував той самий потік: `kworker/2:1-47` (усі 23 запуски за 200 мс).

### 4.5. Питання 5.

`kfree(old)` не можна: читач, який уже встиг узяти вказівник на стару версію всередині `rcu_read_lock()`, ще може її читати, і `kfree` звільнив би пам'ять під ним (use-after-free). Щоб звільняти одразу, довелося б перед `kfree` викликати `synchronize_rcu()`, який чекає закінчення пільгового періоду. Це можна, бо робота з черги може спати, але письменник став би повільним. `kfree_rcu` робить те саме відкладено: ядро звільнить стару версію само, коли жоден читач її вже не тримає.

М'ютекс `cfg_update_lock` потрібен, щоб кілька письменників не замінювали вказівник одночасно, бо «взяти старий, поставити новий» не атомарне. У нас письменник один, тож тут м'ютекс не обов'язковий, але він фіксує правило для всього коду. Третій аргумент `rcu_replace_pointer` (`lockdep_is_held(&cfg_update_lock)`) — це умова для перевірки: lockdep дивиться, чи справді в цей момент утримується м'ютекс. Якщо ні, у `dmesg` з'явиться `suspicious RCU usage`.

`rmmod`, поданий посеред експерименту (`lab12 cfg rcu 2 2000` у фоні), повернув `rmmod=0`, але відпрацював лише після закінчення експерименту (рядок `unloaded` з'явився відразу після рядка з результатом `cfg`). Тобто він чекав приблизно півтори секунди. Порядок прибирання в `lab12_sync_exit` такий: спершу `proc_remove` (нових команд більше не буде, а ті, що виконуються, дочекаємось), потім `cancel_delayed_work_sync` (код роботи зникне разом з модулем, тож вона не має пережити його), і лише тоді `kfree` поточної версії (читачів уже немає).

### 4.6. Питання 6.

У `mode=0` з моїм `transfer_ordered` і `transfers=2000` вийшло `A=-1000 B=3000 sum=2000`. Це збігається з очікуванням: після 2000 переказів на A лишається 1000 − 2000 = −1000, на B 1000 + 2000 = 3000, сума 2000 зберігається. `debug_locks` після цього був 1: lockdep мовчав.

У `mode=1` lockdep надрукував `WARNING: possible circular locking dependency detected`. Класи блокувань: `&acc_a.lock` і `&acc_b.lock` (це два різні класи, бо м'ютекси ініціалізовано двома окремими викликами `mutex_init`). Звіт стосується функції `transfer_naive`, яку викликає `lab12_deadlock_init`. Перший переказ A→B запам'ятав порядок «спершу A, потім B». Другий, B→A, тримає B і береться за A, і це замикає коло. Показаний сценарій: один процесор тримає B і чекає A, а другий тримає A і чекає B (`*** DEADLOCK ***`).

Він повідомив, хоча потік був один і нічого не зависло, бо lockdep перевіряє не те, що сталося, а порядок захоплення класів блокувань: якщо двічі взяти блокування в протилежному порядку, цього досить, щоб довести, що колись два потоки можуть застрягти. `debug_locks` до звіту був 1, після нього 0: lockdep вимкнувся і далі не перевіряє.

### 4.7. Питання 7.

У звіті для `mode=3` є рядки `in_atomic(): 1` (код виконується в атомарному контексті, де спати не можна) і `preempt_count: 1, expected: 0` (лічильник відключень витіснення дорівнює 1, а для місця, де можна спати, має бути 0). Лічильник став 1, бо `spin_lock(&journal_lock)` вимикає витіснення. Рядок `1 lock held by insmod/149: #0: journal_lock ... at: lab12_deadlock_init` показує, яке блокування потік тримає: саме воно робить контекст атомарним.

Модуль надрукував `survived this time`, бо `kmalloc(GFP_KERNEL)` засинає лише коли не вистачає пам'яті, а її було достатньо. Це не означає, що код правильний: `DEBUG_ATOMIC_SLEEP` лається за те, що код міг заснути, а не за те, що заснув. У звичайному ядрі помилка проявилась би рідко і неочікувано, у мить нестачі пам'яті.

Виправити можна двома способами: виділити пам'ять до `spin_lock` (а під блокуванням лише вставити в список) або взяти `GFP_ATOMIC` і перевірити, що результат не NULL.

`tainted` = 4608 = 4096 + 512: прапорець `O` (завантажено зовнішній модуль) і прапорець `W` (ядро вже видало попередження).

### 4.8. Питання 8.

У `mode=2` потоки `lab12/AB` і `lab12/BA` були в стані `DW`: D — неперервний сон (чекають на м'ютекс), W — потоки ядра. `kill -9` не зробив нічого: сигнал діє лише при поверненні в режим користувача, а потік у стані D і так сидить усередині ядра. До того ж потоки ядра самі сигналів не чекають. `rmmod` відповів `Resource temporarily unavailable` (`rmmod=1`): модуль утримується (`__module_get` у init) і його код ще виконується потоками, які не завершилися.

`khungtaskd` повідомив про зависання на 104-й секунді, потоки було запущено на 76-й, тобто приблизно через 28 с (поріг 20 с плюс інтервал перевірки). Цикл видно в його звіті: `INFO: task lab12/AB:177 is blocked on a mutex likely owned by task lab12/BA:178` і навпаки, `lab12/BA:178 ... owned by task lab12/AB:177`. Кожен чекає на м'ютекс, яким володіє інший. Стеки показують, що обидва застрягли в `transfer_naive` на `mutex_lock`.

У свіжій системі lockdep теж надрукував би звіт для `mode=2`, бо порядок блокувань той самий, що в `mode=1`. Але він лише діагностує: потоки все одно застрягнуть, і врятувати від зависання його звіт не може.

### 4.9. Питання 9.

З кількістю потоків ціна росте майже скрізь: `atomic` 29,3 → 51,7 → 93,0 нс (1, 2, 4 потоки), `spin` 2243 → 3937 → 10543 нс, `mutex` 3041 → 4048 → 16688 нс. А `percpu` майже не змінюється (8,6 → 14,2 → 13,3 нс).

`atomic` дорожчає, бо всі потоки змінюють одне й те саме число, тобто один рядок кеша, і він «перелітає» між процесорами; кожна операція чекає, поки рядок дістанеться їй. У `percpu` кожен потік змінює свою копію, ніхто нічим не ділиться, тож конкуренції немає. У `spin` і `mutex` до ціни додається час очікування блокування, бо результат ділиться на кількість ітерацій цілого експерименту.

Порівняння з таблицею на слайді 15 лекції (звичайне ядро, 1 потік): `spin` 46 нс проти мого 2242,6 (у 49 разів дорожче), `mutex` 59 нс проти 3041,1 (у 52 рази). З двома потоками: `spin` 197 нс проти 3936,5 (у 20 разів), `mutex` 232 нс проти 4048,3 (у 17 разів). Мої числа того ж порядку, що й стовпець «налагодж.» на слайді (1149–3670 нс), трохи вищі через іншу машину й чотири віртуальні процесори.

`prove_locking=0` знімає лише частину ціни: `spin` з одним потоком став 2023,4 нс замість 2242,6, тобто мінус 219 нс (близько 10%). Лишається приблизно 2023 нс, це в 44 рази більше за звичайне ядро (46 нс). `prove_locking=0` вимикає лише доведення lockdep, а решта налагоджувальних опцій працює далі: `LOCK_STAT` веде статистику кожного захоплення, `DEBUG_SPINLOCK` і `DEBUG_LOCK_ALLOC` роблять свої перевірки на кожне захоплення блокування, і сама емуляція (TCG) теж додає час.

Для вимірювань продуктивності це означає: міряти треба у звичайному ядрі, без налагоджувальних опцій, і по можливості з KVM, інакше ми міряємо вартість самих перевірок, а не синхронізації.

### 4.10. Питання 10.

З одним і двома читачами (ручні запуски на KVM): `spin` дорожчає вдвічі (234,4 → 482,9 нс), `rw` у 1,3 раза (255,5 → 326,3), `rcu` майже не змінюється (233,1 → 238,5). Найкраще масштабується RCU: читач нічого не блокує і нічого не пише в спільну пам'ять, тому читачі один одному не заважають. У `spin` читачі йдуть по черзі, а `rw` дозволяє їм працювати одночасно, але кожен читач усе одно змінює лічильник читачів у спільній пам'яті. У режимі TCG різниця між `rw` і `rcu` майже зникає (2731 і 2715 нс), на KVM вона помітна.

Що б я вибрала:

- Таблиця маршрутизації: RCU, бо її читають постійно, а змінюють рідко.
- Лічильник отриманих пакетів: дані на кожен процесор, бо його збільшують на кожному пакеті, а суму потрібно рідко.
- Черга запитів до диска: спін-блокування, якщо до неї звертаються з обробника переривання, або м'ютекс, якщо код може спати.
- Лічильник посилань на відкритий файл: атомарна операція (`refcount_t`), бо це одне число, яке треба лише збільшувати і зменшувати.

## 5. Фрагменти виводу команд

### 5.1. Задачі в системі й lockdep

```
# nproc; cat /proc/sys/kernel/hung_task_timeout_secs
4
20
# ps -o pid,ppid,stat,comm | awk 'NR>1' | wc -l
74
# ps -o pid,ppid,stat,comm | awk '$1==2 || $2==2'
    2     0 SW   kthreadd
    3     2 SW   pool_workqueue_
    4     2 IW<  kworker/R-rcu_g
    5     2 IW<  kworker/R-sync_
    6     2 IW<  kworker/R-kvfre
    7     2 IW<  kworker/R-slub_
    8     2 IW<  kworker/R-netns
    9     2 IW   kworker/0:0-eve
   10     2 IW<  kworker/0:0H-ev
   11     2 IW   kworker/0:1
   12     2 IW   kworker/u16:0-e
   13     2 IW<  kworker/R-mm_pe
   14     2 SW   ksoftirqd/0
   15     2 IW   rcu_preempt
   16     2 SW   rcu_exp_par_gp_
   17     2 SW   rcu_exp_gp_kthr
   18     2 SW   migration/0
   19     2 SW   cpuhp/0
   20     2 SW   cpuhp/1
   21     2 SW   migration/1
   22     2 SW   ksoftirqd/1
   23     2 IW   kworker/1:0-slu
   24     2 IW<  kworker/1:0H-ev
   25     2 SW   cpuhp/2
   26     2 SW   migration/2
   27     2 SW   ksoftirqd/2
   28     2 IW   kworker/2:0-slu
   29     2 IW<  kworker/2:0H-ev
   30     2 SW   cpuhp/3
   31     2 SW   migration/3
   32     2 SW   ksoftirqd/3
   33     2 IW   kworker/3:0-ata
   34     2 IW<  kworker/3:0H-kb
   35     2 SW   kdevtmpfs
   36     2 IW<  kworker/R-inet_
   37     2 IW   rcu_tasks_kthre
   38     2 IW   rcu_tasks_trace
   39     2 SW   khungtaskd
   40     2 SW   oom_reaper
   41     2 IW   kworker/u16:1-e
   42     2 IW<  kworker/R-write
   43     2 SW   kcompactd0
   44     2 IW<  kworker/R-kbloc
   45     2 SW   irq/9-acpi
   46     2 IW   kworker/1:1-pm
   47     2 IW   kworker/2:1-mm_
   48     2 IW<  kworker/R-ata_s
   49     2 SW   kswapd0
   50     2 IW<  kworker/0:1H-kb
   51     2 IW<  kworker/R-acpi_
   52     2 SW   scsi_eh_0
   53     2 IW<  kworker/R-scsi_
   54     2 SW   scsi_eh_1
   55     2 IW<  kworker/R-scsi_
   56     2 IW   kworker/u16:2-i
   57     2 IW   kworker/u16:3
   58     2 IW   kworker/0:2
   59     2 IW<  kworker/R-mld
   60     2 IW<  kworker/R-ipv6_
   61     2 IW<  kworker/2:1H-kb
   62     2 IW   kworker/3:1-mm_
   63     2 IW<  kworker/1:1H-kb
   64     2 IW<  kworker/R-ext4-
   80     2 IW<  kworker/3:1H-kb
# ps -o ppid,comm | awk '$1==2 {print $2}' | sed -E 's/[/:].*//' | sort | uniq -c | sort -rn
     37 kworker
      4 migration
      4 ksoftirqd
      4 cpuhp
      1 scsi_eh_1
      1 scsi_eh_0
      1 rcu_tasks_trace
      1 rcu_tasks_kthre
      1 rcu_preempt
      1 rcu_exp_par_gp_
      1 rcu_exp_gp_kthr
      1 pool_workqueue_
      1 oom_reaper
      1 kswapd0
      1 khungtaskd
      1 kdevtmpfs
      1 kcompactd0
      1 irq
# cat /proc/2/cmdline | wc -c
0
# head -3 /proc/lockdep_stats
 lock-classes:                          828 [max: 8192]
 dynamic-keys:                          104
 direct dependencies:                  4258 [max: 32768]
```

### 5.2. Експерименти з лічильником (KVM)

```
# lab12 count atomic 2 1000
count mode=atomic threads=2 iters=1000 expected=2000 got=2000 lost=0 ...
# lab12 count none 1 200000
count mode=none threads=1 iters=200000 expected=200000 got=200000 lost=0 ns=499240 ...
# for i in 1 2 3; do lab12 count none 2 200000; done
count mode=none threads=2 iters=200000 expected=400000 got=319522 lost=80478 ...
count mode=none threads=2 iters=200000 expected=400000 got=319612 lost=80388 ...
count mode=none threads=2 iters=200000 expected=400000 got=212438 lost=187562 ...
# lab12 count none $(nproc) 200000
count mode=none threads=4 iters=200000 expected=800000 got=426323 lost=373677 ...
```

Потоки під час експерименту:

```
# (lab12 count mutex 2 5000000 > /tmp/c.out &); sleep 0.3; ps -o pid,ppid,stat,comm | grep -E 'PID|lab12'
PID   PPID  STAT COMMAND
  190     1 D    lab12
  192     2 RW   lab12/c0
  193     2 RW   lab12/c1
# ps -o comm | grep -c '^lab12/c'
0
```

### 5.3. Експерименти з конфігурацією (KVM, 2 с)

```
cfg mode=none readers=1 ms=2000 reads=387194880 bad=1325 updates=235 ns_per_read=5.1
cfg mode=none readers=2 ms=2000 reads=650459136 bad=1774 updates=247 ns_per_read=6.1
cfg mode=spin readers=1 ms=2000 reads=8522752 bad=0 updates=240 ns_per_read=234.4
cfg mode=spin readers=2 ms=2000 reads=8264704 bad=0 updates=235 ns_per_read=482.9
cfg mode=rw readers=1 ms=2000 reads=7812096 bad=0 updates=246 ns_per_read=255.5
cfg mode=rw readers=2 ms=2000 reads=12239872 bad=0 updates=237 ns_per_read=326.3
cfg mode=rcu readers=1 ms=2000 reads=8563712 bad=0 updates=242 ns_per_read=233.1
cfg mode=rcu readers=2 ms=2000 reads=16745472 bad=0 updates=237 ns_per_read=238.5
```

Трасування `workqueue_execute_start` для `cfg_writer_fn` (`lab12 cfg rcu 1 200`):

```
# grep cfg_writer /sys/kernel/tracing/trace | head -3
     kworker/2:1-47      [002] .....    83.023338: workqueue_execute_start: work struct 0000000005997916: funct]
     kworker/2:1-47      [002] .....    83.031302: workqueue_execute_start: work struct 0000000005997916: funct]
     kworker/2:1-47      [002] .....    83.039287: workqueue_execute_start: work struct 0000000005997916: funct]
# grep cfg_writer /sys/kernel/tracing/trace | awk '{print $1}' | sort | uniq -c
     23 kworker/2:1-47
# zcat /proc/config.gz | grep '^CONFIG_HZ='
CONFIG_HZ=250
```

`dmesg | grep -E 'suspicious RCU usage|WARNING|BUG'` після всіх режимів нічого не вивів. `rmmod` посеред експерименту:

```
# (lab12 cfg rcu 2 2000 &); sleep 0.5; rmmod lab12_sync; echo "rmmod=$?"; ls /proc/lab12_sync
lab12_sync: cfg mode=rcu readers=2 ms=2000 reads=14272512 bad=0 updates=237 ns_per_read=280.0
lab12_sync: unloaded
cat: can't open '/proc/lab12_sync': No such file or directory
rmmod=0
ls: /proc/lab12_sync: No such file or directory
```

### 5.4. Рядок count_lock з /proc/lock_stat

```
# echo 0 > /proc/lock_stat
# lab12 count spin 2 200000 > /dev/null
# grep -A2 count_lock /proc/lock_stat | head -3
                              count_lock:        346595         355618           0.06         305.02       64062
                              ----------
                              count_lock         355618          [<0000000044979ce8>] count_worker+0x7a/0x1b0 []
```

Блокування `count_lock` конфліктувало 355 618 разів із 400 000 захоплень (2 потоки по 200 000 ітерацій), тобто майже кожне захоплення чекало.

### 5.5. mode=0 і lockdep (mode=1)

```
# insmod $D transfers=2000; dmesg | tail -1; rmmod lab12_deadlock
lab12_deadlock: mode=0: 2000 transfers each way, A=-1000 B=3000 sum=2000
# grep debug_locks /proc/lockdep_stats
 debug_locks:                             1
```

```
# insmod $D mode=1; dmesg | sed -n '/mode=1/,$p' | head -60
lab12_deadlock: mode=1: A->B, then B->A, one thread, no pause

======================================================
WARNING: possible circular locking dependency detected
6.18.7-lab12 #1 Tainted: G           O
------------------------------------------------------
insmod/164 is trying to acquire lock:
ffffffffc01ab1e8 (&acc_a.lock){+.+.}-{4:4}, at: transfer_naive+0x3a/0x70 [lab12_deadlock]

but task is already holding lock:
ffffffffc01ab128 (&acc_b.lock){+.+.}-{4:4}, at: transfer_naive+0x27/0x70 [lab12_deadlock]

which lock already depends on the new lock.

the existing dependency chain (in reverse order) is:

-> #1 (&acc_b.lock){+.+.}-{4:4}:
       __mutex_lock+0xd3/0x1280
       mutex_lock_nested+0x1a/0x20
       transfer_naive+0x3a/0x70 [lab12_deadlock]
       lab12_deadlock_init+0x96/0xff0 [lab12_deadlock]
       do_one_initcall+0x7a/0x2d0
       do_init_module+0x63/0x200
       load_module+0x1b00/0x1dd0
       init_module_from_file+0x91/0xd0
       idempotent_init_module+0x12f/0x340
       __x64_sys_finit_module+0x75/0xe0
       x64_sys_call+0x1a74/0x1da0
       do_syscall_64+0x73/0x300
       entry_SYSCALL_64_after_hwframe+0x76/0x7e

-> #0 (&acc_a.lock){+.+.}-{4:4}:
       __lock_acquire+0x14b3/0x2710
       lock_acquire+0xc7/0x2c0
       __mutex_lock+0xd3/0x1280
       mutex_lock_nested+0x1a/0x20
       transfer_naive+0x3a/0x70 [lab12_deadlock]
       lab12_deadlock_init+0xb0/0xff0 [lab12_deadlock]
       do_one_initcall+0x7a/0x2d0
       do_init_module+0x63/0x200
       load_module+0x1b00/0x1dd0
       init_module_from_file+0x91/0xd0
       idempotent_init_module+0x12f/0x340
       __x64_sys_finit_module+0x75/0xe0
       x64_sys_call+0x1a74/0x1da0
       do_syscall_64+0x73/0x300
       entry_SYSCALL_64_after_hwframe+0x76/0x7e

other info that might help us debug this:

 Possible unsafe locking scenario:

       CPU0                    CPU1
       ----                    ----
  lock(&acc_b.lock);
                               lock(&acc_a.lock);
                               lock(&acc_b.lock);
  lock(&acc_a.lock);

 *** DEADLOCK ***

1 lock held by insmod/164:
 #0: ffffffffc01ab128 (&acc_b.lock){+.+.}-{4:4}, at: transfer_naive+0x27/0x70 [lab12_deadlock]

stack backtrace:
CPU: 3 UID: 0 PID: 164 Comm: insmod Tainted: G           O        6.18.7-lab12 #1 PREEMPT(none)
Tainted: [O]=OOT_MODULE
Call Trace:
 <TASK>
 dump_stack_lvl+0x63/0x90
 dump_stack+0x14/0x1a
 print_circular_bug.cold+0x17e/0x1bb
 check_noncircular+0x148/0x160
 __lock_acquire+0x14b3/0x2710
 lock_acquire+0xc7/0x2c0
 __mutex_lock+0xd3/0x1280
 mutex_lock_nested+0x1a/0x20
 transfer_naive+0x3a/0x70 [lab12_deadlock]
 lab12_deadlock_init+0xb0/0xff0 [lab12_deadlock]
 do_one_initcall+0x7a/0x2d0
 do_init_module+0x63/0x200
 load_module+0x1b00/0x1dd0
 init_module_from_file+0x91/0xd0
 idempotent_init_module+0x12f/0x340
 __x64_sys_finit_module+0x75/0xe0
 x64_sys_call+0x1a74/0x1da0
 do_syscall_64+0x73/0x300
 entry_SYSCALL_64_after_hwframe+0x76/0x7e
 </TASK>
lab12_deadlock: mode=1: done, A=1000 B=1000
# grep debug_locks /proc/lockdep_stats
 debug_locks:                             0
```

### 5.6. DEBUG_ATOMIC_SLEEP (mode=3, свіжа система)

```
# insmod $D mode=3; dmesg | sed -n '/mode=3/,$p' | head -30
lab12_deadlock: mode=3: kmalloc(GFP_KERNEL) under a spinlock
BUG: sleeping function called from invalid context at ./include/linux/sched/mm.h:321
in_atomic(): 1, irqs_disabled(): 0, non_block: 0, pid: 149, name: insmod
preempt_count: 1, expected: 0
RCU nest depth: 0, expected: 0
1 lock held by insmod/149:
 #0: ffffffffc01d2058 (journal_lock){+.+.}-{3:3}, at: lab12_deadlock_init+0x139/0xff0 [lab12_deadlock]
CPU: 1 UID: 0 PID: 149 Comm: insmod Tainted: G           O        6.18.7-lab12 #1 PREEMPT(none)
Tainted: [O]=OOT_MODULE
Call Trace:
 <TASK>
 dump_stack_lvl+0x63/0x90
 dump_stack+0x14/0x1a
 __might_resched.cold+0xcc/0xdd
 __might_sleep+0x42/0x70
 __kmalloc_cache_noprof+0x29d/0x570
 lab12_deadlock_init+0x14f/0xff0 [lab12_deadlock]
 do_one_initcall+0x7a/0x2d0
 do_init_module+0x63/0x200
 load_module+0x1b00/0x1dd0
 init_module_from_file+0x91/0xd0
 idempotent_init_module+0x12f/0x340
 __x64_sys_finit_module+0x75/0xe0
 x64_sys_call+0x1a74/0x1da0
 do_syscall_64+0x73/0x300
 entry_SYSCALL_64_after_hwframe+0x76/0x7e
 </TASK>
lab12_deadlock: mode=3: survived this time, but see the BUG above
# cat /proc/sys/kernel/tainted
4608
```

### 5.7. Справжнє взаємоблокування (mode=2) і khungtaskd

```
# insmod $D mode=2; sleep 3; ps -o pid,stat,comm | grep -E 'PID|lab12'
lab12_deadlock: mode=2: two threads, A->B and B->A at once
PID   STAT COMMAND
  177 DW   lab12/AB
  178 DW   lab12/BA
# kill -9 $(pidof lab12/AB); rmmod lab12_deadlock; echo "rmmod=$?"
rmmod: can't unload module 'lab12_deadlock': Resource temporarily unavailable
rmmod=1
```

Звіт `khungtaskd` (перший, на 104-й секунді):

```
INFO: task lab12/AB:177 blocked for more than 20 seconds.
      Tainted: G        W  O        6.18.7-lab12 #1
"echo 0 > /proc/sys/kernel/hung_task_timeout_secs" disables this message.
task:lab12/AB        state:D stack:0     pid:177   tgid:177   ppid:2      task_flags:0x208040
Call Trace:
 <TASK>
 __schedule+0x3c9/0xb30
 schedule+0x39/0x140
 schedule_preempt_disabled+0x14/0x30
 __mutex_lock+0x738/0x1280
 mutex_lock_nested+0x1a/0x20
 transfer_naive+0x3a/0x70 [lab12_deadlock]
 transfer_thread+0x27/0x80 [lab12_deadlock]
 kthread+0x11c/0x230
 ret_from_fork+0x181/0x1f0
 ret_from_fork_asm+0x1a/0x30
 </TASK>
INFO: task lab12/AB:177 is blocked on a mutex likely owned by task lab12/BA:178.
INFO: task lab12/BA:178 blocked for more than 20 seconds.
      Tainted: G        W  O        6.18.7-lab12 #1
task:lab12/BA        state:D stack:0     pid:178   tgid:178   ppid:2      task_flags:0x208040
Call Trace:
 <TASK>
 __schedule+0x3c9/0xb30
 schedule+0x39/0x140
 schedule_preempt_disabled+0x14/0x30
 __mutex_lock+0x738/0x1280
 mutex_lock_nested+0x1a/0x20
 transfer_naive+0x3a/0x70 [lab12_deadlock]
 transfer_thread+0x27/0x80 [lab12_deadlock]
 kthread+0x11c/0x230
 ret_from_fork+0x181/0x1f0
 ret_from_fork_asm+0x1a/0x30
 </TASK>
INFO: task lab12/BA:178 is blocked on a mutex likely owned by task lab12/AB:177.
```

## 6. Використання ШІ

- Сервіс: Claude (Anthropic).
- Дата: 13 грудня 2026 р.
- Що саме зроблено: пояснення понять (потоки ядра, черга робіт, гонка, RCU, lockdep, `khungtaskd`), підказки щодо фрагмента ядра і запропонована реалізація TODO 1–6, яку я застосувала й перевірила тестом `lab12-test.py`, розбір виводів команд (зокрема чому `t_threads` не проходить на KVM), розрахунок медіан і оформлення звіту. Усі команди на стенді виконувала я.

## 7. Висновки

У цій роботі я запустила потоки ядра, які збільшують спільний лічильник п'ятьма способами, і побачила, що без захисту втрачається від третини до половини збільшень, а розірвана конфігурація трапляється раз на сотні тисяч читань, тож жоден невеликий тест її не помітить. Ціна захисту росте не від самого блокування, а від конкуренції за нього: `atomic` із чотирма потоками коштує втричі більше, ніж з одним, `spin` і `mutex` ще більше, а дані на кожен процесор не дорожчають зовсім.

Для даних, які читають часто, а змінюють рідко, я б брала RCU: з двома читачами ціна читання майже не змінилась (233 → 238 нс), а `spin` подорожчав удвічі. Для лічильників, які тільки збільшують і рідко читають, потрібні дані на кожен процесор. Для одного числа, яке треба змінити без очікування, достатньо атомарної операції. М'ютекс потрібен там, де код під блокуванням може спати, а спін-блокування там, де не може (і тоді під ним не можна `kmalloc(GFP_KERNEL)`). Щоб уникнути взаємоблокування, достатньо одного глобального порядку захоплення блокувань, як у `transfer_ordered`.

Ядро ловить три помилки на різних етапах: lockdep показує можливе взаємоблокування ще до того, як воно сталося, `DEBUG_ATOMIC_SLEEP` лається, коли код міг заснути, хоча ще не заснув, а `khungtaskd` повідомляє про зависання вже після того, як воно сталося. Ці перевірки вмикаються лише в налагоджувальному ядрі, а воно у 20–50 разів повільніше, тож вимірювати продуктивність треба у звичайному ядрі.

# ЛР 13. Сітнікова, КІ-31

## 1. Середовище виконання

- Система: Ubuntu 26.04 LTS у WSL 2 на Windows 11, архітектура x86-64. Ядро WSL: 6.18.33.2-microsoft-standard-WSL2.
- Процесор: Intel(R) Core(TM) i7-7700 CPU @ 3.60GHz, 4 ядра по 2 потоки, 8 логічних процесорів (`nproc` = 8).
- `/dev/kvm` є (`crw-rw---- root kvm`), стенд працював з KVM.
- Гість отримав 2 віртуальні процесори (`-smp 2`, типове значення для цієї роботи).
- Buildroot: 2026.08.1 (`git describe`).
- Ядро стенда: 6.18.7-lab13 (налагоджувальне, з lockdep, `HARDENED_USERCOPY`, `brd` і `null_blk` модулями).

## 2. Перевірка автоматичним тестом

```
python3 ../../../tools/lab13-test.py . --output ~/br-lab13 --buildroot ~/buildroot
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
OK   t_register
OK   t_readwrite
OK   t_blocking
OK   t_nonblock_poll
OK   t_ioctl
OK   t_concurrent
OK   t_unload
OK   t_clean_log
OK   t_block
SKIP t_bench: не вказано --bench
OK   t_poweroff

Виміряно:
  hostname             lab13-sitnikova
  release              6.18.7-lab13
  ko_bytes             22544
  accel                KVM, -smp 2
  nproc                2
  major                250
  epoll_wake_ms        203
  lock_stat_d_lock     очікувань 0, захоплень 9889
  tainted              4096
  block_queues         vda: [none] mq-deadline kyber  mq=2 | nullb0: [none] mq-deadline kyber  mq=2 | ram0: bio mq=0

18/18
```

Три прогони з ключем `--bench` (KVM, `-smp 2`) дали 19/19 кожен. Виміряні величини з першого з них:

```
Виміряно:
  hostname             lab13-sitnikova
  release              6.18.7-lab13
  ko_bytes             22544
  accel                KVM, -smp 2
  nproc                2
  major                250
  epoll_wake_ms        201
  lock_stat_d_lock     очікувань 0, захоплень 9672
  tainted              4096
  block_queues         vda: [none] mq-deadline kyber  mq=2 | nullb0: [none] mq-deadline kyber  mq=2 | ram0: bio mq=0
  bench
    dev bs=1                 0.4 МБ/с, 2125.0 нс/Б, 1 Б на read
    pipe bs=1                0.6 МБ/с, 1503.6 нс/Б, 1 Б на read
    dev bs=64                28.7 МБ/с, 33.2 нс/Б, 64 Б на read
    pipe bs=64               39.0 МБ/с, 24.5 нс/Б, 64 Б на read
    dev bs=512               230.7 МБ/с, 4.1 нс/Б, 512 Б на read
    pipe bs=512              304.0 МБ/с, 3.1 нс/Б, 512 Б на read
    dev bs=4096              477.7 МБ/с, 2.0 нс/Б, 4096 Б на read
    pipe bs=4096             2246.3 МБ/с, 0.4 нс/Б, 4096 Б на read
    dev bs=65536             618.9 МБ/с, 1.5 нс/Б, 4096 Б на read
    pipe bs=65536            1827.2 МБ/с, 0.5 нс/Б, 65536 Б на read
    dev(64K) bs=65536        5580.8 МБ/с, 0.2 нс/Б, 65536 Б на read
    wbench /dev/ram0         295.0 МБ/с, 13.24 мкс на write
    wbench /dev/ram0 direct  924.4 МБ/с, 4.23 мкс на write
    wbench /dev/nullb0 direct 1024.1 МБ/с, 3.81 мкс на write
    wbench /dev/null         5214.2 МБ/с, 0.75 мкс на write
```

З другого і третього прогонів (медіани беру за таблицями в розділі 3) `lock_stat_d_lock` показав 0 очікувань при 9622 і 9734 захопленнях.

## 3. Вимірювання

Режим KVM, `-smp 2`, три прогони `lab13-test.py --bench`, у таблицях медіани по кожній клітинці.

### 3.1. Пристрій і канал (читання, порція в байтах)

| Розмір порції, Б    | lab13-0: МБ/с | нс на байт | Б на read | канал: МБ/с | нс на байт |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|
| 1                   | 0,4           | 2125,0     | 1         | 0,6         | 1519,6     |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|
| 64                  | 28,2          | 33,8       | 64        | 39,0        | 24,5       |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|
| 512                 | 222,2         | 4,3        | 512       | 300,5       | 3,2        |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|
| 4096                | 517,1         | 1,8        | 4096      | 2031,1      | 0,5        |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|
| 65536               | 548,3         | 1,7        | 4096      | 1569,2      | 0,6        |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|
| 65536, буфер 64 КіБ | 5580,8        | 0,2        | 65536     | —           | —          |
|--------------------:|--------------:|-----------:|----------:|------------:|-----------:|

Рядок з буфером 64 КіБ має великий розкид між прогонами (5580,8; 3264,1 і 6932,4 МБ/с), тому тут медіана менш надійна, ніж в інших рядках.

### 3.2. Запис 16 МіБ порціями по 4096 Б

|          Куди           | МБ/с   | мкс на write |
|------------------------:|-------:|-------------:|
| /dev/null               | 5214,2 | 0,75         |
|------------------------:|-------:|-------------:|
| /dev/ram0 через кеш     | 303,0  | 12,89        |
|------------------------:|-------:|-------------:|
| /dev/ram0, O_DIRECT     | 944,1  | 4,14         |
|------------------------:|-------:|-------------:|
| /dev/nullb0, O_DIRECT   | 1024,1 | 3,81         |
|------------------------:|-------:|-------------:|

### 3.3. Лічильники /sys/block/nullb0/stat (запис 4096 порцій по 4 КіБ)

|            Стан            | поле 5, запити | поле 6, злиті | поле 7, секторів |
|---------------------------:|---------------:|--------------:|-----------------:|
| до                         | 0              | 0             | 0                |
|---------------------------:|---------------:|--------------:|-----------------:|
| після запису з O_DIRECT    | 4096           | 0             | 32768            |
|---------------------------:|---------------:|--------------:|-----------------:|
| після запису через кеш     | 4229 (+133)    | 3963          | 65536 (+32768)   |
|---------------------------:|---------------:|--------------:|-----------------:|

## 4. Відповіді на питання до звіту

### 4.1. Питання 1.

Номери (старший, молодший): `/dev/null` 1,3; `/dev/zero` 1,5; `/dev/ttyS0` 4,64; `/dev/vda` 254,0. У `/dev/null` і `/dev/zero` однаковий старший номер, бо їх обслуговує один драйвер `mem` (у `/proc/devices` це рядок `1 mem`), а різняться вони молодшим номером. Те саме для `/dev/urandom` (1,9).

Вузол пристрою не звичайний файл: перша літера в `ls -l` не `-`, а `c` (символьний) чи `b` (блоковий, `/dev/vda`), а на місці розміру стоять два числа через кому: старший і молодший номери.

Ядро стенда має драйвери virtio: `virtio_balloon`, `virtio_blk`, `virtio_console`, `virtio_gpu`, `virtio_input`, `virtio_net`, `virtio_rproc_serial`, `virtio_scsi`. До реальних пристроїв прив'язані два: `virtio0` до `virtio_net` (мережа) і `virtio1` до `virtio_blk` (диск `/dev/vda`).

Трасування `write` до `/dev/null` показало ланцюжок `ksys_write` → `fdget_pos` і `vfs_write` → `write_null`. Функція драйвера називається `write_null`, вона виконується 0,155 мкс.

### 4.2. Питання 2.

Драйвер отримав старший номер 250. Його вибрало ядро через `alloc_chrdev_region` з динамічних номерів, які роздають згори вниз: 254 `pps`, 253 `ptp`, 252 `bsg`, 251 `mei` уже були зайняті, тож наступним вільним став 250. Тому він і відрізняється від сусідів.

Молодші номери `/dev/lab13-0` і `/dev/lab13-1` дорівнюють 0 і 1. Їх задає код: `alloc_chrdev_region(&devt, 0, ndevs, ...)` віддає драйверу молодші від 0 до `ndevs-1`, а пристрій номер `i` реєструється як `MKDEV(major, i)`.

З відкритим дескриптором 3 `lab13ctl stats` показав `opens=2`: один відкритий файл це мій дескриптор 3, а другий відкрила сама програма `lab13ctl` для команди `stats`.

Права `crw-rw-rw-` замість `crw-------` задає функція `lab13_devnode`, яку підключено в структурі класу (`.devnode = lab13_devnode`): вона ставить `*mode = 0666`. Без неї devtmpfs створив би вузол із правами 0600 і власником root.

Якщо в `lab13_dev_setup` викликати `cdev_add` до `kmalloc` буфера, то після `cdev_add` `open` може прийти будь-якої миті, а `d->buf`, м'ютекс і черги ще не готові: `read` чи `write` розіменує NULL або візьме неініціалізований м'ютекс, і це Oops. Тест цього, найімовірніше, не помітить, бо вікно між `cdev_add` і `kmalloc` триває мікросекунди, і відкрити пристрій саме тоді нікому: пристрій відкривають лише після того, як `modprobe` завершився.

### 4.3. Питання 3.

Поки дескриптор 3 був відкритий, `rmmod` відповів `Resource temporarily unavailable` (модуль зайнятий). Це зробило поле `d->cdev.owner = THIS_MODULE`: при відкритті файла ядро бере посилання на модуль-власник cdev, і `rmmod` не вивантажує модуль, поки є хоч одне таке посилання.

Без цього `rmmod` пройшов би, а код модуля зник би з пам'яті. Якщо процес після цього викликав би `read`, ядро перейшло б за адресою функції, якої вже немає, і сталося б Oops.

Після вивантаження (коли дескриптор закрито) у `/proc/devices` рядка `lab13` немає (`grep -c lab13` дав 0), вузлів `/dev/lab13-*` немає, каталогу `/sys/class/lab13` теж немає.

`modprobe lab13_ring ndevs=9` відповів `Invalid argument`: `lab13_init` перевіряє `ndevs > LAB13_MAXDEVS` (максимум 4) на самому початку і повертає `-EINVAL` до будь-якої реєстрації. Нічого не було зареєстровано, тому й прибирати нічого, і в системі нічого не лишилося.

### 4.4. Питання 4.

`dd`, що читав порожній пристрій, був у стані `S`: він спав у `wait_event_interruptible` на черзі `readq`. Його розбудив `echo wake > /dev/lab13-0`: `write` поклав у буфер 5 байтів і викликав `wake_up_interruptible(&d->readq)`.

Після `head -c 5000` у `/dev/lab13-1` було 4096 байтів (весь буфер), а `head` у цей час спав (стан `S`) на черзі `writeq`, бо буфер повний і лишилось дописати 904 байти.

`read` з `bs=8192` віддав 4096 байтів, усе, що було в буфері. Тому `dd` надрукував `0+1 records in`: перше число показує повні блоки по 8192 байти (їх 0), а друге (після плюса) неповні блоки (один). Запис `1+0` означав би один повний блок. Після цього `head` прокинувся (його розбудив `read`) і дописав решту 904 байти, тому `used` став 904.

`stats` для `lab13-1` показав `reads_blocked=0 writes_blocked=1`: письменник засинав один раз. Для `lab13-0` було `reads_blocked=2` (спали `dd` і `cat`).

`kill` завершив `cat`, що спав у `read`, бо сон був `wait_event_interruptible`: сигнал його перериває, функція повертає ненуль, а драйвер повертає `-ERESTARTSYS`, і ядро обробляє сигнал (процес завершується). Якби був `wait_event` без `_interruptible`, процес спав би в стані `D` і сигнал його не розбудив: його не можна було б ні вбити, ні перервати, поки хтось не розбудить його записом.

### 4.5. Питання 5.

`lab13ctl efault` показав `write=EFAULT read=EFAULT ioctl=EFAULT unknown=ENOTTY`. Oops не стався, бо `copy_to_user` і `copy_from_user` перевіряють, що адреса належить простору користувача, переживають збій сторінки через таблицю виключень і повертають кількість нескопійованих байтів. Драйвер бачить ненуль і повертає `-EFAULT`, а не розіменовує поганий указівник.

М'ютекс перед сном я відпускаю в `lab13_read` в циклі `while (d->used == 0)`: `mutex_unlock(&d->lock)` стоїть перед `wait_event_interruptible`, а після сну я знову беру його (`mutex_lock_interruptible`). Так само в `lab13_write` перед сном на `writeq`. Якби не відпускати: читач спить, тримаючи м'ютекс. Письменник, який має покласти дані і розбудити читача, спершу бере м'ютекс у `write` і чекає, поки читач його віддасть. А читач чекає даних від письменника. Обидва чекають одне одного вічно.

Після пробудження `d->used` перевіряють знову, бо між пробудженням і тим, як я знову взяла м'ютекс, інший читач міг забрати дані. Умова `wait_event_interruptible` була істинною в момент пробудження, але без м'ютекса, і до моменту, коли я його взяла, вона могла знову стати хибною. Тому після `mutex_lock` стоїть цикл `while (d->used == 0)`, який перевіряє ще раз.

### 4.6. Питання 6.

На порожньому пристрої `poll` показав `ready=1 in=0 out=1`: читати нічого, а писати можна. З даними (після `echo x`) `ready=1 in=1 out=1`.

`epoll` у `lab13ctl wake` прокинувся приблизно через 202 мс (у тесті 201–204 мс), це затримка, яку задала сама програма перед записом. Якби `lab13_poll` не викликав `poll_wait`, `epoll` не підписався б на черги `readq` і `writeq`, тому `wake_up_interruptible` після запису його не розбудив би: він спав би до кінця таймауту (або вічно).

`poll` повертає `out=1`, навіть коли в буфері є дані, бо маска `EPOLLOUT` залежить лише від наявності вільного місця (`used < size`), а буфер на 4096 байтів не повний.

### 4.7. Питання 7.

Номер `LAB13_IOC_GET_STATS` дорівнює `0x8028bb02`. Розбір по полях: напрям (біти 31–30) дорівнює 2, тобто «читання» (`_IOC_READ`, `_IOR`); розмір (біти 29–16) дорівнює `0x28` = 40; магічний байт (біти 15–8) `0xBB`; номер команди (біти 7–0) 2.

Число 40 це `sizeof(struct lab13_stats)`: два `__u64` (8 + 8 = 16 байтів) і шість `__u32` (6 × 4 = 24 байти), разом 40.

`resize` з даними в буфері повернув `EBUSY`: новий буфер не можна підставити, поки старий не порожній, бо дані втратилися б. `resize` з розміром 5 повернув `EINVAL`: розмір менший за мінімальний 16 (`LAB13_MINBUF`).

Новий буфер виділяють до `mutex_lock`, бо `kmalloc(GFP_KERNEL)` може заснути (ядро може звільняти пам'ять), а спати під м'ютексом довго погано: усі `read`, `write`, `poll` і атрибути sysfs чекали б на ньому. Старий буфер звільняють після `mutex_unlock`, бо `kfree` не потребує блокування (вказівник уже підмінено) і так критична секція коротша.

Через sysfs я б віддала прості значення, які зручно читати з оболонки одним числом: `used` і `size`. Через `ioctl` лише те, що не вкладається в одне число або змінює стан: знімок статистики (кілька полів узгоджено, під одним м'ютексом), `clear` і `resize` (дії з аргументом і перевіркою).

### 4.8. Питання 8.

`/dev/ram0` має номери 1,0: старший номер 1 драйвер `brd` займає сам (фіксований, `ramdisk` у `/proc/devices`). `/dev/nullb0` має 253,0 (драйвер `null_blk`), `/dev/vda` 254,0 (`virtio_blk`): обидва номери виділило ядро динамічно.

Планувальники `vda` і `nullb0`: `[none] mq-deadline kyber`, вибрано `none`; черг `mq` у кожного по дві (каталоги `0` і `1`).

У `/dev/ram0` немає ні `scheduler`, ні `mq`, бо `brd` не працює через чергу запитів blk-mq: він обробляє `bio` напряму (функція `submit_bio` драйвера), у тесті це показано як `ram0: bio mq=0`.

На `/dev/ram0` вдалося зробити простір підкачки (`mkswap`, `swapon`, у `/proc/swaps` він з'явився), а `swapon /dev/lab13-0` відмовив (`Invalid argument`): підкачці потрібен блоковий пристрій або звичайний файл, а `lab13-0` символьний потік байтів без блоків.

`/sys/block/nullb0/stat` після 4096 записів з `O_DIRECT`: запитів на запис 4096 (поле 5), злитих 0 (поле 6), секторів записано 32768 (поле 7). До драйвера дійшло 4096 запитів: кожен `write` став окремим запитом, і їх нічого було зливати. Після 4096 записів через кеш: запитів додалося 133 (поле 5: 4096 → 4229), злитих 3963 (поле 6), секторів знову +32768 (65536). Дані спершу потрапили в сторінковий кеш, а коли їх скидали на пристрій, сусідні сторінки блоковий шар злив у великі запити: 133 + 3963 = 4096, тобто драйвер отримав лише 133 запити замість 4096, а обсяг даних той самий.

Для `/dev/ram0` лічильники `stat` лишилися нулями і до, і після запису (`wbench` на ньому виконався): `brd` як bio-драйвер не веде цієї статистики.

### 4.9. Питання 9.

Ціна байта швидко падає з розміром порції: 2125 нс на байт при порції 1 Б, 33,8 при 64 Б, 4,3 при 512 Б і 1,8 при 4096 Б. Фіксована ціна одного виклику приблизно однакова: 2125 нс при 1 Б і 33,8 × 64 ≈ 2160 нс при 64 Б, тобто близько 2,1 мкс на `read` (системний виклик, блокування, пробудження) і від розміру порції вона не залежить. Тому при малих порціях майже вся ціна це ціна виклику. Копіювання саме по собі дешеве: канал при порції 4096 Б коштує 0,5 нс на байт, тобто близько 2 мкс на виклик, і це майже стільки ж, скільки виклик на 1 Б. Пристрій при 4096 Б коштує близько 7,4 мкс на виклик, тож зайві =5 мкс це не копіювання, а засинання й пробудження.

З порцією 65536 Б `read` повертає не більше 4096, бо весь буфер пристрою має розмір 4096 байтів, а в ньому не може бути більше даних, ніж його розмір. Канал за замовчуванням має буфер 64 КіБ, тому віддає 65536.

З порцією 512 Б пристрій майже встигає за каналом (222 проти 300 МБ/с), а з 4096 відстає майже вчетверо (517 проти 2031 МБ/с). Причина в розмірі буфера. Буфер пристрою це рівно одна порція 4096 Б: письменник заповнює його весь і засинає, читач прокидається, забирає все, засинає, письменник прокидається, і так на кожні 4 КіБ дві зміни контексту й два пробудження. Канал має 64 КіБ (16 порцій), тому письменник і читач працюють паралельно і сплять рідко. Із порцією 512 Б у буфер вміщується 8 порцій, тож засинань мало.

Коли буфер став 64 КіБ, швидкість зросла в десять разів (548 → 5581 МБ/с) і навіть перевищила канал (1569 МБ/с): тепер `read` повертає 65536 Б, письменник і читач рідко засинають, а ціна виклику ділиться на 65536 байтів. Розкид між прогонами тут великий (3264–6932 МБ/с), тож це число приблизне.

### 4.10. Питання 10.

`write` на `/dev/null` коштує 0,75 мкс, а на `/dev/nullb0` з `O_DIRECT` 3,81 мкс, хоча носія в `nullb0` немає взагалі. Різниця 3,06 мкс це ціна самого блокового шару: створення `bio`, запиту, постановка в чергу `blk-mq` і завершення (і закріплення сторінок для прямого запису).

Запис на `/dev/ram0` через сторінковий кеш (12,89 мкс) повільніший, ніж з `O_DIRECT` (4,14 мкс), хоча кеш мав би пришвидшувати. Дані копіюються двічі: спершу з процесу в сторінку кеша, а потім з кеша в сторінки `brd`. До цього додаються виділення і облік сторінок кеша. З `O_DIRECT` копіювання одне, прямо в `brd`. Для диска в пам'яті кеш нічого не прискорює: носій і так швидкий, а дані читати знову ніхто не буде.

Кеш окупиться для повільного носія, наприклад диска. Запис повертається одразу, коли дані потрапили в кеш, а на пристрій їх скидають пізніше. Блоковий шар зливає сусідні сторінки у великі запити: у `nullb0` було злито 3963 запити з 4096, до драйвера дійшло лише 133. Для диска це набагато менше й більші операції. А ще повторне читання тих самих даних береться з пам'яті.

## 5. Фрагменти виводу команд

### 5.1. Пристрої стенда (частина 1)

```
# ls -l /dev/null /dev/zero /dev/urandom /dev/ttyS0 /dev/console /dev/vda
crw-------    1 root     root        5,   1 Dec 14 20:15 /dev/console
crw-rw-rw-    1 root     root        1,   3 Dec 14 20:15 /dev/null
crw-------    1 root     root        4,  64 Dec 14 20:15 /dev/ttyS0
crw-rw-rw-    1 root     root        1,   9 Dec 14 20:15 /dev/urandom
brw-------    1 root     root      254,   0 Dec 14 20:15 /dev/vda
crw-rw-rw-    1 root     root        1,   5 Dec 14 20:15 /dev/zero
# cat /proc/devices
Character devices:
  1 mem
  2 pty
  3 ttyp
  4 /dev/vc/0
  4 tty
  4 ttyS
  5 /dev/tty
  5 /dev/console
  5 /dev/ptmx
  7 vcs
 10 misc
 13 input
116 alsa
128 ptm
136 pts
180 usb
189 usb_device
226 drm
251 mei
252 bsg
253 ptp
254 pps

Block devices:
  8 sd
 65 sd
 66 sd
 67 sd
 68 sd
 69 sd
 70 sd
 71 sd
128 sd
129 sd
130 sd
131 sd
132 sd
133 sd
134 sd
135 sd
254 virtblk
259 blkext
# ls -l /sys/dev/char/1:3
lrwxrwxrwx    1 root     root             0 Dec 14 20:15 /sys/dev/char/1:3 -> ../../devices/virtual/mem/null
# cat /sys/class/tty/ttyS0/dev /sys/class/tty/ttyS0/uevent
4:64
MAJOR=4
MINOR=64
DEVNAME=ttyS0
# mount | grep devtmpfs
devtmpfs on /dev type devtmpfs (rw,relatime,size=106752k,nr_inodes=26688,mode=755)
# ls /sys/bus/virtio/drivers/ | tr '\n' ' '; echo
virtio_balloon virtio_blk virtio_console virtio_gpu virtio_input virtio_net virtio_rproc_serial virtio_scsi
# for d in /sys/bus/virtio/devices/virtio*; do echo $(basename $d) $(basename $(readlink $d/driver)); done
virtio0 virtio_net
virtio1 virtio_blk
```

Трасування `write` до `/dev/null`:

```
 0)   0.216 us    |    fdget_pos();
 0)               |    vfs_write() {
 0)   0.155 us    |      write_null();
 0)   0.620 us    |    }
 0)   1.425 us    |  }
 0)               |  ksys_write() {
 0)   0.167 us    |    fdget_pos();
 0)               |    vfs_write() {
 0)               |      __might_sleep() {
 0)   0.188 us    |        __might_resched();
 0)   0.512 us    |      }
```

### 5.2. Реєстрація і вивантаження (частина 2)

```
# modprobe lab13_ring; dmesg | tail -1
lab13_ring: major=250 ndevs=2 bufsize=4096
# grep lab13 /proc/devices; ls -l /dev/lab13-*
250 lab13
crw-rw-rw-    1 root     root      250,   0 Dec 14 20:25 /dev/lab13-0
crw-rw-rw-    1 root     root      250,   1 Dec 14 20:25 /dev/lab13-1
# ls /sys/class/lab13/lab13-0/; cat /sys/class/lab13/lab13-0/dev /sys/class/lab13/lab13-0/size /sys/class/lab13/lab13-0/used
dev        power      size       subsystem  uevent     used
250:0
4096
0
```

```
# exec 3< /dev/lab13-0; lab13ctl stats /dev/lab13-0; rmmod lab13_ring; exec 3<&-
stats minor=0 size=4096 used=0 opens=2 bytes_read=0 bytes_written=0 reads_blocked=0 writes_blocked=0
rmmod: can't unload module 'lab13_ring': Resource temporarily unavailable
# rmmod lab13_ring; grep -c lab13 /proc/devices; ls /dev/lab13-* /sys/class/lab13
lab13_ring: unloaded
0
ls: /dev/lab13-*: No such file or directory
ls: /sys/class/lab13: No such file or directory
# modprobe lab13_ring ndevs=3; ls /dev/lab13-*; rmmod lab13_ring; modprobe lab13_ring ndevs=9
lab13_ring: major=250 ndevs=3 bufsize=4096
/dev/lab13-0  /dev/lab13-1  /dev/lab13-2
lab13_ring: unloaded
modprobe: can't load module lab13_ring (updates/lab13_ring.ko): Invalid argument
# grep -c lab13 /proc/devices; ls /dev/lab13-* /sys/class/lab13 2>&1 | head -3
0
ls: /dev/lab13-*: No such file or directory
ls: /sys/class/lab13: No such file or directory
```

### 5.3. Читання, запис, сон (частина 3)

```
# echo hello > /dev/lab13-0; cat /sys/class/lab13/lab13-0/used
6
# dd if=/dev/lab13-0 bs=64 count=1
hello
0+1 records in
0+1 records out
# dd if=/dev/lab13-0 bs=64 count=1 & sleep 1; ps -o pid,stat,args | grep '[d]d if'
  157 S    dd if /dev/lab13-0 bs 64 count 1
# echo wake > /dev/lab13-0; sleep 0.5
wake
0+1 records in
0+1 records out
[1]+  Done                       dd if=/dev/lab13-0 bs=64 count=1
# head -c 5000 /dev/zero > /dev/lab13-1 & sleep 1; cat /sys/class/lab13/lab13-1/used; ps -o pid,stat,args | grep '[h]ead'
4096
  162 S    head -c 5000 /dev/zero
# dd if=/dev/lab13-1 of=/dev/null bs=8192 count=1; sleep 0.5; cat /sys/class/lab13/lab13-1/used
0+1 records in
0+1 records out
904
[1]+  Done                       head -c 5000 /dev/zero 1>/dev/lab13-1
# lab13ctl stats /dev/lab13-1
stats minor=1 size=4096 used=904 opens=1 bytes_read=4096 bytes_written=5000 reads_blocked=0 writes_blocked=1
# lab13ctl nonblock /dev/lab13-0
nonblock read=EAGAIN filled=4096 write=EAGAIN
# lab13ctl efault /dev/lab13-0
efault write=EFAULT read=EFAULT ioctl=EFAULT unknown=ENOTTY
# cat /dev/lab13-0 & sleep 0.5; kill %1; sleep 0.5; jobs
[1]+  Terminated                 cat /dev/lab13-0
# lab13ctl stats /dev/lab13-0
stats minor=0 size=4096 used=0 opens=1 bytes_read=16 bytes_written=4117 reads_blocked=2 writes_blocked=0
```

### 5.4. poll і ioctl (частина 4)

```
# lab13ctl clear /dev/lab13-1
clear result=OK
# lab13ctl poll /dev/lab13-0; echo x > /dev/lab13-0; lab13ctl poll /dev/lab13-0; lab13ctl clear /dev/lab13-0
poll ready=1 in=0 out=1
poll ready=1 in=1 out=1
clear result=OK
# lab13ctl wake /dev/lab13-0
wake woke=1 after_ms=202 bytes=5
# lab13ctl resize /dev/lab13-1 8192; cat /sys/class/lab13/lab13-1/size
resize result=OK
8192
# echo data > /dev/lab13-1; lab13ctl resize /dev/lab13-1 1024; lab13ctl resize /dev/lab13-1 5
resize result=EBUSY
resize result=EINVAL
# lab13ctl stats /dev/lab13-1; lab13ctl clear /dev/lab13-1
stats minor=1 size=8192 used=5 opens=1 bytes_read=4096 bytes_written=5005 reads_blocked=0 writes_blocked=1
clear result=OK
# printf '%x\n' $(( (2 << 30) | (40 << 16) | (0xBB << 8) | 2 ))
8028bb02
# dmesg | grep -E 'BUG|WARNING|Oops|suspicious'
```

Остання команда нічого не вивела.

### 5.5. Блокові пристрої (частина 5)

```
# modprobe brd rd_nr=1 rd_size=16384; modprobe null_blk
brd: module loaded
null_blk: disk nullb0 created
null_blk: module loaded
# ls -l /dev/ram0 /dev/nullb0 /dev/vda
brw-------    1 root     root      253,   0 Dec 14 20:28 /dev/nullb0
brw-------    1 root     root        1,   0 Dec 14 20:28 /dev/ram0
brw-------    1 root     root      254,   0 Dec 14 20:25 /dev/vda
# grep -A20 'Block devices' /proc/devices
Block devices:
  1 ramdisk
  8 sd
 ...
253 nullb
254 virtblk
259 blkext
# for d in vda nullb0 ram0; do echo $d; cat /sys/block/$d/queue/scheduler; ls /sys/block/$d/mq; done
vda
[none] mq-deadline kyber
0  1
nullb0
[none] mq-deadline kyber
0  1
ram0
cat: can't open '/sys/block/ram0/queue/scheduler': No such file or directory
ls: /sys/block/ram0/mq: No such file or directory
```

```
# mkswap /dev/ram0 && swapon /dev/ram0 && cat /proc/swaps && swapoff /dev/ram0
Setting up swapspace version 1, size = 16773120 bytes
Adding 16380k swap on /dev/ram0.  Priority:-2 extents:1 across:16380k SS
Filename                                Type            Size            Used            Priority
/dev/ram0                               partition       16380           0               -2
# swapon /dev/lab13-0
swapon: /dev/lab13-0: Invalid argument
```

```
# echo --- nullb0 до; cat /sys/block/nullb0/stat
       1        0        8        0        0        0        0        0        0        0        0        0        0        0   0
# lab13ctl wbench /dev/nullb0 4096 16 direct; cat /sys/block/nullb0/stat
wbench file=/dev/nullb0 bs=4096 direct=1 bytes=16777216 ms=16 MBps=979.9 us_per_call=3.99
       1        0        8        0     4096        0    32768        0        0        0        0        0        0        0   0
# lab13ctl wbench /dev/nullb0 4096 16; cat /sys/block/nullb0/stat
wbench file=/dev/nullb0 bs=4096 direct=0 bytes=16777216 ms=38 MBps=418.7 us_per_call=9.33
       1        0        8        0     4229     3963    65536        0        0       12        0        0        0        0   0
# cat /sys/block/ram0/stat   (до)
       0        0        0        0        0        0        0        0        0        0        0        0        0        0   0
# lab13ctl wbench /dev/ram0 4096 16
wbench file=/dev/ram0 bs=4096 direct=0 bytes=16777216 ms=51 MBps=316.7 us_per_call=12.34
# cat /sys/block/ram0/stat   (після)
       0        0        0        0        0        0        0        0        0        0        0        0        0        0   0
```

## 6. Використання ШІ

- Сервіс: Claude (Anthropic).
- Дата: 14 грудня 2026 р.
- Що саме зроблено: пояснення понять (cdev, `file_operations`, черги очікування, `poll`, `ioctl`, `blk-mq`), підказки щодо фрагмента ядра і запропонована реалізація TODO 2–7, яку я застосувала й перевірила тестом `lab13-test.py`, розбір виводів команд, розрахунок медіан і оформлення звіту. Усі команди на стенді виконувала я.

## 7. Висновки

У цій роботі я написала драйвер символьного пристрою `lab13_ring`: від реєстрації номерів, `cdev` і вузла в `/dev` до читання й запису з копіюванням через межу ядра, сну читача й письменника, `poll` і `ioctl`. Я побачила, що за `echo`, `dd` і `cat` стоїть функція з `file_operations`, що поганий указівник дає `EFAULT`, а не Oops, і що без `cdev.owner = THIS_MODULE` модуль можна було б вивантажити під відкритим файлом.

У драйвері все спільне (кільце, `head`, `tail`, `used`, `size` і статистику) захищає м'ютекс. Спін-блокування тут не годиться, бо під захистом викликаються `copy_to_user` і `copy_from_user`, які можуть заснути на сторінковому збої, а `kmalloc(GFP_KERNEL)` у `resize` теж може спати. Перед сном у `read` і `write` м'ютекс треба відпускати, інакше читач і письменник чекали б один одного вічно. Тест показав, що блокування не конкурували: 0 очікувань при близько 9700 захопленнях.

Символьний пристрій підходить для потоку байтів без довільного доступу: термінал, датчик, наш буфер. Блоковий потрібен для носія з адресованими блоками, на якому можна зробити файлову систему: диск, розділ, диск у пам'яті. Між процесом і блоковим драйвером стоять сторінковий кеш і блоковий шар, тому запис із ним для диска в пам'яті навіть повільніший (12,9 проти 4,1 мкс), а для повільного диска він окупається, бо зливає запити: у `nullb0` 3963 із 4096.

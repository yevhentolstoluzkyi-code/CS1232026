# ЛР 13. Шетілова, КІ-31

## 1. Середовище виконання

- Хост: WSL 2, Ubuntu 26.04.1, користувач `anya`, процесор Intel Core i3-3120M @ 2.50 GHz, 4 логічні процесори, близько 3,8 GiB пам'яті.
- Апаратної віртуалізації немає (`vmx`/`svm` = 0), тому QEMU працює в режимі TCG, без KVM. Тест показує `accel: TCG, -smp 2`.
- Гість отримав 2 віртуальні процесори (`-smp 2`, типове значення для цієї роботи), `nproc` у гості = 2.
- Збірка: Buildroot 2026.08.1, зовнішнє дерево `br2-external`, виходи в `~/br-lab13`. Повна збірка зайняла 76 хв 52 с без помилок, у модулі `lab13_ring` попереджень компілятора немає.
- Ядро стенда: 6.18.7-lab13, налагоджувальне (lockdep, `LOCK_STAT`, `DEBUG_ATOMIC_SLEEP`), `HARDENED_USERCOPY=y`, `BLK_DEV_RAM=m` (`brd`), `BLK_DEV_NULL_BLK=m` (`null_blk`).
- Ім'я хоста стенда `lab13-shetilova`, banner `Welcome to LAB13 (KI-31_Shetilova)`.

## 2. Перевірка автоматичним тестом

Команда: `python3 ~/CS1232026/tools/lab13-test.py . --output ~/br-lab13 --buildroot ~/buildroot --bench`. Три прогони поспіль у TCG, `-smp 2`, і всі три дали 19/19 з першого разу.

| Прогін | Результат | Час |
|---|---|---|
| 1 | 19/19 | 2 хв 59 с |
| 2 | 19/19 | 2 хв 49 с |
| 3 | 19/19 | 2 хв 46 с |

Вивід третього прогону:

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
OK   t_bench
OK   t_poweroff

Виміряно:
  hostname             lab13-shetilova
  release              6.18.7-lab13
  ko_bytes             22240
  accel                TCG, -smp 2
  nproc                2
  major                250
  epoll_wake_ms        216
  lock_stat_d_lock     очікувань 0, захоплень 9794
  tainted              4096
  block_queues         vda: [none] mq-deadline kyber  mq=2 | nullb0: [none] mq-deadline kyber  mq=2 | ram0: bio mq=0

19/19
```

У всіх трьох прогонах: `major` = 250, `ko_bytes` = 22240, `tainted` = 4096 (лише прапорець `O` від зовнішнього модуля, без `W`), очікувань на `d->lock` 0 при 9673–9794 захопленнях.

## 3. Вимірювання

Усі значення нижче — медіани по кожній клітинці з трьох прогонів `--bench`. Режим TCG, `-smp 2`. Емуляція робить кожен системний виклик і кожне перемикання контексту в десятки разів дорожчими, ніж на KVM, тож абсолютні числа великі, а висновки про співвідношення лишаються тими самими.

### 3.1. Читання: пристрій `/dev/lab13-0` і канал

| Розмір порції, Б | lab13-0: МБ/с | нс на байт | Б на read | канал: МБ/с | нс на байт |
|---:|---:|---:|---:|---:|---:|
| 1 | 0,0 | 62284,2 | 1 | 0,0 | 40007,8 |
| 64 | 1,0 | 945,0 | 64 | 1,5 | 646,1 |
| 512 | 7,5 | 126,7 | 512 | 11,3 | 84,5 |
| 4096 | 11,8 | 80,9 | 4096 | 79,9 | 11,9 |
| 65536 | 10,8 | 88,0 | 4096 | 52,3 | 18,2 |
| 65536, буфер 64 КіБ | 138,6 | 6,9 | 65536 | — | — |

Для порції 1 Б швидкість менша за 0,1 МБ/с, тому тест показує 0,0.

### 3.2. Запис 16 МіБ порціями по 4096 Б

| Куди | МБ/с | мкс на write |
|---|---:|---:|
| /dev/null | 633,6 | 6,17 |
| /dev/ram0 через кеш | 10,3 | 381,07 |
| /dev/ram0, O_DIRECT | 25,0 | 155,95 |
| /dev/nullb0, O_DIRECT | 24,4 | 160,14 |

### 3.3. Лічильники `/sys/block/nullb0/stat` (4096 записів по 4 КіБ)

| Стан | поле 5, запити на запис | поле 6, злиті | поле 7, секторів записано |
|---|---:|---:|---:|
| до | 0 | 0 | 0 |
| після запису з O_DIRECT | 4096 | 0 | 32768 |
| після запису через кеш | 4229 (+133) | 3963 | 65536 (+32768) |

Для `/dev/ram0` усі лічильники лишилися нулями і до, і після запису.

## 4. Відповіді на питання

### 1. Номери пристроїв, virtio і шлях write до /dev/null

Номери (старший, молодший): `/dev/null` 1,3; `/dev/zero` 1,5; `/dev/ttyS0` 4,64; `/dev/vda` 254,0 (ще `/dev/urandom` 1,9 і `/dev/console` 5,1). У `/dev/null` і `/dev/zero` однаковий старший номер, бо їх обслуговує один драйвер `mem` (у `/proc/devices` це рядок `1 mem`): старший номер вибирає драйвер, а молодший лише розрізняє пристрої цього драйвера.

Вузол пристрою не є звичайним файлом: першою літерою в `ls -l` стоїть `c` (символьний) або `b` (блоковий, як `/dev/vda`), а на місці розміру два числа через кому: старший і молодший номери. Даних у вузлі немає, лише ці номери.

Ядро стенда має драйвери virtio: `virtio_balloon`, `virtio_blk`, `virtio_console`, `virtio_gpu`, `virtio_input`, `virtio_net`, `virtio_rproc_serial`, `virtio_scsi`. До реальних пристроїв прив'язані лише два: `virtio0` до `virtio_net` (мережа) і `virtio1` до `virtio_blk` (диск `/dev/vda`).

Трасувальник `function_graph` показав шлях `write`: `ksys_write` → `fdget_pos` і `vfs_write` → `write_null`. Функція драйвера називається `write_null`, у трасі вона виконувалась 24,4 мкс. Час завищений і накладними витратами самого трасувальника, і TCG: в одному із записів усередину потрапило навіть переривання таймера (`irq_enter_rcu`, `tick_handle_periodic`).

### 2. Реєстрація драйвера

Драйвер отримав старший номер 250. Його вибрало ядро: `alloc_chrdev_region` роздає динамічні номери з кінця діапазону, а 254 (`pps`), 253 (`ptp`), 252 (`bsg`) і 251 (`mei`) уже зайняті іншими драйверами, тож наступним вільним став 250. Тому він відрізняється від сусідів.

Молодші номери `/dev/lab13-0` і `/dev/lab13-1` дорівнюють 0 і 1. Їх задає мій код: `alloc_chrdev_region(&lab13_devt, 0, ndevs, …)` віддає драйверу молодші від 0 до `ndevs-1`, а пристрій номер `i` реєструється як `MKDEV(MAJOR(lab13_devt), i)`.

Поки дескриптор 3 був відкритий, `lab13ctl stats` показав `opens=2`: один відкритий файл це мій дескриптор 3, а другий відкрила сама програма `lab13ctl` для команди `stats`.

Права `crw-rw-rw-` замість `crw-------` задає функція `lab13_devnode`, яку підключено в структурі класу (`.devnode = lab13_devnode`): вона ставить `*mode = 0666`. Без неї devtmpfs створив би вузол із правами 0600 для root.

Якби в `lab13_dev_setup` викликати `cdev_add` до `kmalloc` буфера, то після `cdev_add` `open` могло б прийти будь-якої миті, а `d->buf`, м'ютекс і черги ще не готові: `read` розіменував би NULL або взяв неініціалізований м'ютекс, і це Oops. Тест цього, найімовірніше, не помітить, бо пристрій відкривають лише після того, як `modprobe` завершився, а вікно між `cdev_add` і `kmalloc` триває мікросекунди. Тому в моєму `lab13_dev_setup` усе потрібне для `open` (буфер, м'ютекс, дві черги) готується до `cdev_add`.

### 3. Вивантаження з відкритим файлом

Поки дескриптор 3 був відкритий, `rmmod` відповів `Resource temporarily unavailable`. Це зробило поле `d->cdev.owner = THIS_MODULE`: коли хтось відкриває файл, ядро бере посилання на модуль-власника cdev, і `rmmod` не вивантажує модуль, поки є хоч одне таке посилання.

Без цього поля `rmmod` пройшов би, і код модуля та структури `d` зникли б із пам'яті. Тоді `read` від процесу, що тримає файл, перейшов би за адресою функції, якої вже немає, і сталося б Oops.

Після вивантаження (дескриптор закрито) рядка `lab13` у `/proc/devices` немає (`grep -c` дав 0), вузлів `/dev/lab13-*` немає, каталогу `/sys/class/lab13` теж.

`modprobe lab13_ring ndevs=9` відповів `Invalid argument`: `lab13_init` перевіряє `ndevs > LAB13_MAXDEVS` (максимум 4) на самому початку і повертає `-EINVAL` до будь-якої реєстрації. Нічого не було зареєстровано, тому й прибирати нічого, і в системі нічого не лишилося.

### 4. Сон читача і письменника

`dd`, що читав порожній пристрій, був у стані `S`: він спав у `wait_event_interruptible` на черзі `readq`. Розбудив його `echo wake > /dev/lab13-0`: `write` поклав у буфер 5 байтів і викликав `wake_up_interruptible(&d->readq)`.

Після `head -c 5000 /dev/zero > /dev/lab13-1` у пристрої було 4096 байтів (весь буфер), а `head` у цей час спав (стан `S`) на черзі `writeq`: буфер повний, а дописати лишалося ще 904 байти.

`read` з `bs=8192` віддав 4096 байтів, усе, що було в буфері. Тому `dd` надрукував `0+1 records in`: перше число показує повні блоки по 8192 байти (їх 0), а друге (після плюса) неповні (один). Запис `1+0` означав би один повний блок. Після цього `head` прокинувся (його розбудив `read`, який звільнив місце) і дописав решту 904 байти, тому `used` став 904.

`stats` для `lab13-1` показав `reads_blocked=0 writes_blocked=1`: письменник засинав один раз. Для `lab13-0` було `reads_blocked=2` (спали `dd` і `cat`).

`kill` завершив `cat`, що спав у `read`, бо сон був `wait_event_interruptible`: сигнал його перериває, функція повертає ненуль, а драйвер повертає `-ERESTARTSYS`, і ядро обробляє сигнал (процес завершується). Якби був `wait_event` без `_interruptible`, процес спав би в стані `D`, сигнал його не розбудив би, і його не можна було б ні вбити, ні перервати, поки хтось не розбудить його записом.

### 5. Поганий вказівник, м'ютекс перед сном

`lab13ctl efault` показав `write=EFAULT read=EFAULT ioctl=EFAULT unknown=ENOTTY`. Oops не стався, бо `copy_to_user`, `copy_from_user` і `get_user` перевіряють, що адреса належить простору користувача, переживають збій сторінки і повертають кількість нескопійованих байтів. Драйвер бачить ненуль і повертає `-EFAULT`, а не розіменовує поганий вказівник. Коли копіювання вдалося лише частково, `read` і `write` повертають кількість уже переданих байтів (і зсувають `tail`/`head` рівно на них), а `-EFAULT` лише тоді, коли не скопійовано жодного.

М'ютекс перед сном я відпускаю в `lab13_read` у циклі `while (d->used == 0)`: `mutex_unlock(&d->lock)` стоїть прямо перед `wait_event_interruptible` (і перед поверненням `-EAGAIN`), а після пробудження я знову беру його через `mutex_lock_interruptible`. Так само в `lab13_write` перед сном на `writeq`. Якби його не відпускати, читач спав би, тримаючи м'ютекс. Письменник, який має покласти дані й розбудити читача, спершу бере м'ютекс у `write` і чекає, поки читач його віддасть, а читач чекає даних від письменника. Обидва чекали б один одного вічно.

Після пробудження `d->used` перевіряють знову, бо умову `wait_event_interruptible` перевіряє без м'ютекса. Поки я знову брала м'ютекс, інший читач міг забрати дані, і умова знову стала хибною. Тому після `mutex_lock_interruptible` цикл `while` перевіряє `d->used` ще раз.

### 6. poll і epoll

На порожньому пристрої `poll` показав `ready=1 in=0 out=1`: читати нічого, писати можна. З даними (після `echo x`) показав `ready=1 in=1 out=1`.

`epoll` у `lab13ctl wake` прокинувся приблизно через 217 мс (у тесті 216–218 мс). Значення стабільне й не залежить від навантаження, тож це, найімовірніше, затримка, яку програма робить перед записом, плюс накладні витрати емуляції. Якби `lab13_poll` не викликав `poll_wait`, `epoll` не підписався б на черги `readq` і `writeq`, тому `wake_up_interruptible` після запису його не розбудив би: він спав би до кінця таймауту або вічно.

`poll` повертає `out=1`, навіть коли в буфері є дані, бо маска `EPOLLOUT` залежить лише від наявності вільного місця (`used < size`), а буфер на 4096 байтів не заповнений.

### 7. Номер команди ioctl і resize

Номер `LAB13_IOC_GET_STATS` дорівнює `0x8028bb02`. Розбір по полях: напрям (біти 31–30) дорівнює 2, тобто «читання» (`_IOC_READ`); розмір (біти 29–16) дорівнює `0x28` = 40; магічний байт (біти 15–8) `0xBB`; номер команди (біти 7–0) 2. Число 40 це `sizeof(struct lab13_stats)`: два 64-бітних лічильники байтів (16) і шість 32-бітних полів (24), разом 40.

`resize` з даними в буфері повернув `EBUSY`: підміняти буфер, поки старий не порожній, не можна, бо дані втратилися б. `resize` з розміром 5 повернув `EINVAL`: це менше за мінімальний розмір 16 (`LAB13_MINBUF`).

Новий буфер виділяють до `mutex_lock`, бо `kmalloc(GFP_KERNEL)` може заснути (ядро може звільняти пам'ять), а спати під м'ютексом погано: усі `read`, `write`, `poll` і атрибути sysfs чекали б на ньому. Старий буфер звільняють після `mutex_unlock`, бо вказівник уже підмінено і `kfree` не потребує блокування, тож критична секція коротша. У моєму коді один виклик `kfree` після розблокування звільняє зайвий буфер: старий, якщо підміна відбулася, або щойно виділений, якщо повернулося `EBUSY`.

Через sysfs я б віддала прості значення, які зручно читати з оболонки одним числом: `used` і `size`. Через `ioctl` лише те, що не вкладається в одне число або змінює стан: знімок статистики (кілька полів узгоджено, під одним м'ютексом), `clear` і `resize` (дії з аргументом і перевіркою).

### 8. Блокові пристрої поруч

Номери: `/dev/ram0` має 1,0: старший номер 1 драйвер `brd` займає сам (фіксований, `ramdisk` у `/proc/devices`). `/dev/nullb0` має 253,0 (драйвер `null_blk`), `/dev/vda` 254,0 (`virtio_blk`, у `/proc/devices` це `virtblk`): обидва старші номери виділило ядро динамічно.

Планувальники в `vda` і `nullb0` однакові: `[none] mq-deadline kyber`, вибрано `none`; апаратних черг `mq` у кожного по дві (каталоги `0` і `1`).

У `/dev/ram0` немає ні `scheduler`, ні `mq`, бо `brd` не працює через чергу запитів blk-mq: він обробляє `bio` напряму у своїй функції `submit_bio`. Тест показує це як `ram0: bio mq=0`.

Простір підкачки на `/dev/ram0` зробити вдалося (`mkswap`, `swapon`, у `/proc/swaps` він з'явився на 16380 КіБ), а `swapon /dev/lab13-0` відмовив (`Invalid argument`): підкачці потрібен блоковий пристрій або звичайний файл, а `lab13-0` символьний потік байтів без блоків.

Лічильники `/sys/block/nullb0/stat` після 4096 записів з `O_DIRECT`: запитів на запис 4096 (поле 5), злитих 0 (поле 6), секторів записано 32768 (поле 7), тобто 16 МіБ по 512 Б. До драйвера дійшло 4096 запитів: кожен `write` став окремим запитом, і зливати було нічого. Після 4096 записів через кеш: запитів додалося 133 (поле 5: 4096 → 4229), злитих 3963 (поле 6), секторів знову +32768 (65536). Дані спершу потрапили в сторінковий кеш, а коли їх скидали на пристрій, блоковий шар злив сусідні сторінки у великі запити: 133 + 3963 = 4096, тобто драйвер отримав лише 133 запити замість 4096, а обсяг даних той самий. Для `/dev/ram0` усі лічильники лишилися нулями: `brd`, імовірно, як bio-драйвер не веде цієї статистики.

### 9. Ціна порції і буфер

Ціна одного байта швидко падає з розміром порції: 62 284 нс на байт при порції 1 Б, 945 при 64 Б, 126,7 при 512 Б і 80,9 при 4096 Б. Якщо перерахувати на один виклик `read`, то на пристрої він коштує приблизно 62 мкс при 1 Б, 60 мкс при 64 Б (945 × 64) і 65 мкс при 512 Б, тобто фіксована ціна виклику (системний виклик, блокування, пробудження) близько 60 мкс і від розміру порції майже не залежить. Для каналу так само: приблизно 40, 41 і 43 мкс. Тому на малих порціях майже вся ціна це ціна виклику. Копіювання саме по собі дешеве: у каналу від 512 до 4096 Б виклик дорожчає лише з 43,3 до 48,7 мкс, тобто приблизно 1,5 нс на додатковий байт.

З порцією 65536 Б `read` повертає не більше 4096, бо весь буфер пристрою має розмір 4096 байтів, а даних у ньому не може бути більше за його розмір. Канал за замовчуванням має буфер 64 КіБ, тому віддає 65536.

З порцією 512 Б пристрій встигає за каналом (7,5 проти 11,3 МБ/с), а з 4096 відстає майже в сім разів (11,8 проти 79,9 МБ/с). Виклик `read` на пристрої при 4096 Б коштує приблизно 331 мкс (80,9 × 4096) замість очікуваних 65–70: зайві близько 266 мкс це не копіювання, а засинання й пробудження. Буфер пристрою це рівно одна порція 4096 Б: письменник заповнює його весь і засинає, читач прокидається, забирає все й засинає, письменник прокидається, і так на кожні 4 КіБ дві зміни контексту й два пробудження. Канал має 64 КіБ (16 порцій), тому письменник і читач працюють паралельно і сплять рідко. З порцією 512 Б у буфер вміщується 8 порцій, тож засинань мало.

Коли буфер став 64 КіБ, швидкість зросла в 12,8 разу (10,8 → 138,6 МБ/с) і навіть втричі перевищила канал (52,3 МБ/с): тепер `read` повертає 65536 Б, письменник і читач рідко засинають, а ціна виклику ділиться на 65536 байтів.

### 10. Ціна блокового шару і кеш

`write` на `/dev/null` коштує 6,17 мкс, а на `/dev/nullb0` з `O_DIRECT` 160,14 мкс, хоча носія в `nullb0` немає взагалі. Різниця близько 154 мкс це ціна самого блокового шару: створення `bio`, запиту, постановка в чергу `blk-mq` і завершення плюс закріплення сторінок користувача для прямого запису. На емульованому процесорі (TCG) це все дорожче, ніж на реальному.

Запис на `/dev/ram0` через сторінковий кеш (381,07 мкс) приблизно в 2,4 разу повільніший, ніж з `O_DIRECT` (155,95 мкс), хоча кеш мав би пришвидшувати. Дані копіюються двічі: спершу з процесу в сторінку кешу, а потім з кешу в сторінки `brd`. До цього додаються виділення сторінок кешу і їхній облік. З `O_DIRECT` копіювання одне, одразу в `brd`. Для диска в пам'яті кеш нічого не прискорює: носій і так швидкий, а дані читати повторно ніхто не збирається.

Кеш окупиться для повільного носія, наприклад жорсткого диска. Запис повертається одразу, як дані потрапили в кеш, а на пристрій їх скидають пізніше. Блоковий шар зливає сусідні сторінки у великі запити: у `nullb0` злито 3963 із 4096 запитів, до драйвера дійшло лише 133 (поле 6). Для диска це набагато менше й більші операції, і повторне читання тих самих даних береться з пам'яті.

## 5. Зведена таблиця результатів

| Показник | Значення |
|---|---|
| Автотест | 19/19 у трьох прогонах |
| Середовище | TCG, `-smp 2`, ядро 6.18.7-lab13 |
| Старший номер драйвера | 250 |
| Розмір `lab13_ring.ko` | 22 240 Б |
| `tainted` | 4096 (лише `O`) |
| Захоплень `d->lock` / очікувань | 9673–9794 / 0 |
| Час пробудження `epoll` | 216–218 мс |
| Читання 4096 Б: пристрій / канал | 11,8 / 79,9 МБ/с |
| Читання 65536 Б, буфер 64 КіБ | 138,6 МБ/с (у 12,8 раза швидше за буфер 4 КіБ) |
| Запис 4 КіБ: /dev/null / nullb0 O_DIRECT | 6,17 / 160,14 мкс |
| Запис 4 КіБ: ram0 кеш / ram0 O_DIRECT | 381,07 / 155,95 мкс |
| nullb0, 4096 записів через кеш | 133 запити, 3963 злито |

## 6. Фрагменти виводу

### 6.1. Пристрої стенда (частина 1)

```
# ls -l /dev/null /dev/zero /dev/urandom /dev/ttyS0 /dev/console /dev/vda
crw-------    1 root     root        5,   1 Dec 15 21:55 /dev/console
crw-rw-rw-    1 root     root        1,   3 Dec 15 21:54 /dev/null
crw-------    1 root     root        4,  64 Dec 15 21:54 /dev/ttyS0
crw-rw-rw-    1 root     root        1,   9 Dec 15 21:54 /dev/urandom
brw-------    1 root     root      254,   0 Dec 15 21:54 /dev/vda
crw-rw-rw-    1 root     root        1,   5 Dec 15 21:54 /dev/zero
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
 ...
254 virtblk
259 blkext
# ls -l /sys/dev/char/1:3
lrwxrwxrwx    1 root     root             0 Dec 15 21:55 /sys/dev/char/1:3 -> ../../devices/virtual/mem/null
# cat /sys/class/tty/ttyS0/dev /sys/class/tty/ttyS0/uevent
4:64
MAJOR=4
MINOR=64
DEVNAME=ttyS0
# mount | grep devtmpfs
devtmpfs on /dev type devtmpfs (rw,relatime,size=106752k,nr_inodes=26688,mode=755)
# ls /sys/bus/virtio/drivers/ ; ls -l /sys/bus/virtio/devices/virtio*/driver
virtio_balloon       virtio_gpu           virtio_rproc_serial
virtio_blk           virtio_input         virtio_scsi
virtio_console       virtio_net
lrwxrwxrwx    1 root     root             0 Dec 15 21:55 /sys/bus/virtio/devices/virtio0/driver -> ../../../../bus/virtio/drivers/virtio_net
lrwxrwxrwx    1 root     root             0 Dec 15 21:55 /sys/bus/virtio/devices/virtio1/driver -> ../../../../bus/virtio/drivers/virtio_blk
```

У блоці `Block devices` пропущено рядки `sd` (старші номери 8, 65–71, 128–135), які не стосуються роботи.

Трасування `write` до `/dev/null`:

```
 0) + 10.179 us   |    fdget_pos();
 0)               |    vfs_write() {
 0) + 24.393 us   |      write_null();
 0) + 59.787 us   |    }
 0) ! 107.686 us  |  }
 0)               |  ksys_write() {
 0) + 15.767 us   |    fdget_pos();
 0)               |    vfs_write() {
 0) + 12.624 us   |      irq_enter_rcu();
 0)               |      __sysvec_apic_timer_interrupt() {
 0)               |        tick_handle_periodic() {
```

### 6.2. Реєстрація і вивантаження (частина 2)

```
# modprobe lab13_ring; dmesg | tail -1
[  222.390678] lab13_ring: major=250 ndevs=2 bufsize=4096
# grep lab13 /proc/devices; ls -l /dev/lab13-*
250 lab13
crw-rw-rw-    1 root     root      250,   0 Dec 15 21:58 /dev/lab13-0
crw-rw-rw-    1 root     root      250,   1 Dec 15 21:58 /dev/lab13-1
# ls /sys/class/lab13/lab13-0/; cat /sys/class/lab13/lab13-0/dev /sys/class/lab13/lab13-0/size /sys/class/lab13/lab13-0/used
dev        power      size       subsystem  uevent     used
250:0
4096
0
# exec 3< /dev/lab13-0; lab13ctl stats /dev/lab13-0; rmmod lab13_ring; exec 3<&-
stats minor=0 size=4096 used=0 opens=2 bytes_read=0 bytes_written=0 reads_blocked=0 writes_blocked=0
rmmod: can't unload module 'lab13_ring': Resource temporarily unavailable
# rmmod lab13_ring; grep -c lab13 /proc/devices; ls /dev/lab13-* /sys/class/lab13
[  233.977931] lab13_ring: unloaded
0
ls: /dev/lab13-*: No such file or directory
ls: /sys/class/lab13: No such file or directory
# modprobe lab13_ring ndevs=3; ls /dev/lab13-*; rmmod lab13_ring; modprobe lab13_ring ndevs=9
[  234.444816] lab13_ring: major=250 ndevs=3 bufsize=4096
/dev/lab13-0  /dev/lab13-1  /dev/lab13-2
[  234.613346] lab13_ring: unloaded
modprobe: can't load module lab13_ring (updates/lab13_ring.ko): Invalid argument
# grep -c lab13 /proc/devices; ls /dev/lab13-* /sys/class/lab13 2>&1 | head -3
0
ls: /dev/lab13-*: No such file or directory
ls: /sys/class/lab13: No such file or directory
```

### 6.3. Читання, запис, сон (частина 3)

```
# modprobe lab13_ring
[  251.231841] lab13_ring: major=250 ndevs=2 bufsize=4096
# echo hello > /dev/lab13-0; cat /sys/class/lab13/lab13-0/used
6
# dd if=/dev/lab13-0 bs=64 count=1
hello
0+1 records in
0+1 records out
# dd if=/dev/lab13-0 bs=64 count=1 & sleep 1; ps -o pid,stat,args | grep '[d]d if'
  173 S    dd if /dev/lab13-0 bs 64 count 1
# echo wake > /dev/lab13-0; sleep 0.5
wake
0+1 records in
0+1 records out
[1]+  Done                       dd if=/dev/lab13-0 bs=64 count=1
# head -c 5000 /dev/zero > /dev/lab13-1 & sleep 1; cat /sys/class/lab13/lab13-1/used; ps -o pid,stat,args | grep '[h]ead'
4096
  178 S    head -c 5000 /dev/zero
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
stats minor=0 size=4096 used=0 opens=1 bytes_read=11 bytes_written=4110 reads_blocked=2 writes_blocked=0
```

### 6.4. poll і ioctl (частина 4)

```
# lab13ctl clear /dev/lab13-1
clear result=OK
# lab13ctl poll /dev/lab13-0; echo x > /dev/lab13-0; lab13ctl poll /dev/lab13-0; lab13ctl clear /dev/lab13-0
poll ready=1 in=0 out=1
poll ready=1 in=1 out=1
clear result=OK
# lab13ctl wake /dev/lab13-0
wake woke=1 after_ms=217 bytes=5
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

### 6.5. Блокові пристрої (частина 5)

```
# modprobe brd rd_nr=1 rd_size=16384; modprobe null_blk
[  335.763599] brd: module loaded
[  335.976198] null_blk: disk nullb0 created
[  335.977896] null_blk: module loaded
# ls -l /dev/ram0 /dev/nullb0 /dev/vda; grep -A20 'Block devices' /proc/devices
brw-------    1 root     root      253,   0 Dec 15 22:00 /dev/nullb0
brw-------    1 root     root        1,   0 Dec 15 22:00 /dev/ram0
brw-------    1 root     root      254,   0 Dec 15 21:54 /dev/vda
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
# mkswap /dev/ram0 && swapon /dev/ram0 && cat /proc/swaps && swapoff /dev/ram0
Setting up swapspace version 1, size = 16773120 bytes
[  336.945812] Adding 16380k swap on /dev/ram0.  Priority:-2 extents:1 across:16380k SS
Filename                                Type            Size            Used            Priority
/dev/ram0                               partition       16380           0               -2
# swapon /dev/lab13-0
swapon: /dev/lab13-0: Invalid argument
```

Лічильники запису і `/sys/block/ram0/stat` до і після:

```
# cat /sys/block/nullb0/stat
       1        0        8        0        0        0        0        0        0        4        0 ...
# lab13ctl wbench /dev/nullb0 4096 16 direct; cat /sys/block/nullb0/stat
wbench file=/dev/nullb0 bs=4096 direct=1 bytes=16777216 ms=684 MBps=23.4 us_per_call=166.94
       1        0        8        0     4096        0    32768        0        0      124        0 ...
# lab13ctl wbench /dev/nullb0 4096 16;        cat /sys/block/nullb0/stat
wbench file=/dev/nullb0 bs=4096 direct=0 bytes=16777216 ms=1243 MBps=12.9 us_per_call=303.53
       1        0        8        0     4229     3963    65536        0        0      612        0 ...
# cat /sys/block/ram0/stat          (до)
       0        0        0        0        0        0        0        0        0        0        0 ...
# lab13ctl wbench /dev/ram0 4096 16
wbench file=/dev/ram0 bs=4096 direct=0 bytes=16777216 ms=1580 MBps=10.1 us_per_call=385.78
# cat /sys/block/ram0/stat          (після)
       0        0        0        0        0        0        0        0        0        0        0 ...
# dmesg | grep -E 'BUG|WARNING|Oops|suspicious'
```

Остання команда нічого не вивела. У рядках `stat` показано перші 11 полів із 17 (решта нулі).

## 7. Висновки

У цій роботі я написала символьний драйвер `lab13_ring`: від реєстрації номерів, `cdev`, класу й вузла в `/dev` до читання й запису з копіюванням через межу ядра, сну читача й письменника на чергах очікування, `poll`/`epoll` і команд `ioctl`. Я побачила, що за `echo`, `dd` і `cat` стоїть функція зі структури `file_operations` (шлях `ksys_write` → `vfs_write` → `write_null` видно в трасі), що поганий вказівник дає `-EFAULT`, а не Oops, і що без `cdev.owner = THIS_MODULE` модуль можна було б вивантажити під відкритим файлом.

У драйвері все спільне (кільце, `head`, `tail`, `used`, `size`, статистику) захищає м'ютекс, а не спін-блокування: під захистом викликаються `copy_to_user` і `copy_from_user`, які можуть заснути на сторінковому збої, а `kmalloc(GFP_KERNEL)` у `resize` теж може спати. Перед сном у `read` і `write` м'ютекс треба відпускати, інакше читач і письменник чекали б один одного вічно, а після пробудження умову треба перевіряти ще раз, бо дані міг забрати інший читач. Блокування між потоками не змагалися: у `lock_stat` 0 очікувань на `d->lock` при близько 9700 захопленнях, а в `dmesg` жодного попередження.

Розмір буфера визначає швидкість: пристрій з буфером 4 КіБ відставав від каналу майже в сім разів на порції 4096 Б (на кожні 4 КіБ дві зміни контексту), а з буфером 64 КіБ став у 12,8 раза швидшим і обігнав канал.

Символьний пристрій підходить для потоку байтів без довільного доступу: термінал, датчик, наш буфер. Блоковий потрібен для носія з адресованими блоками, на якому можна зробити файлову систему чи підкачку: диск, розділ, диск у пам'яті (у `/dev/lab13-0` `swapon` відмовив, у `/dev/ram0` спрацював). Між процесом і блоковим драйвером стоять сторінковий кеш і блоковий шар, тому для диска в пам'яті запис через кеш навіть повільніший (381 проти 156 мкс), а для повільного носія кеш окупається, бо зливає запити: у `nullb0` 3963 із 4096.

## 8. Використання ШІ

Під час цієї роботи я користувалася асистентом Claude (Anthropic, чат на claude.ai) 15–16 грудня 2026 року.

**Що зробив асистент:**
- пояснив умову й порядок частин роботи;
- написав код для TODO 1–7: рядки фрагмента конфігурації ядра, зміни в `defconfig` (hostname і banner) і драйвер `lab13_ring.c` (реєстрація, `open`/`release`, `read` і `write` зі сном, `poll`, `ioctl`);
- підготував послідовність команд для збирання, експериментів у QEMU, вимірювань і запусків автотесту;
- розібрав виводи команд, порахував медіани з трьох прогонів.

**Що зроблено на моєму комп'ютері:**
- усі команди виконувалися у WSL 2 (Ubuntu 26.04.1) і в QEMU: збирання образу `~/br-lab13` (76 хв 52 с), експерименти частин 1–5, три прогони `lab13-test.py --bench` (19/19);
- виводи в розділах 2, 3 і 6 скопійовані з терміналу без змін;
- результат закомічено в гілку `lab13-shetilova`.

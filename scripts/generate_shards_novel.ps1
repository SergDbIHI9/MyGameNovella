# =============================================================================
#  generate_shards_novel.ps1 — генератор сценария «Осколки Прошлого» (v0.9.4)
#
#  Включает:
#  - 3 полноценные 2D пиксельные головоломки (Exploration: yuna_room, misty_shrine, glass_labyrinth);
#  - Погодные эффекты (Rain, Fog, Fireflies, Shards, None);
#  - Сцены с 2 персонажами одновременно (с затемнением неактивного собеседника);
#  - Блокнот расследования (NoteAdd / NoteCross), Достижения (Achievement), AutoSave;
#  - Пропускаемого персонажа (Мио) и 4 полноценные концовки.
# =============================================================================
$ErrorActionPreference = 'Stop'

$scenes = [System.Collections.Generic.List[hashtable]]::new()
$idByKey = @{}
$nameByKey = @{}

function New-SceneId([string]$key) {
    if (-not $idByKey.ContainsKey($key)) {
        $idByKey[$key] = [guid]::NewGuid().ToString()
    }
    return $idByKey[$key]
}

# Цветовые темы диалогового окна по мирам
$THEME_REAL     = @{ win = '';        acc = '';        hdr = '#5C6FD6' }
$THEME_FLASH    = @{ win = '#1F1914'; acc = '#D99B4E'; hdr = '#C98A3E' }
$THEME_FOG      = @{ win = '#0F1722'; acc = '#4A90B8'; hdr = '#3E7FA6' }
$THEME_ARCHIVE  = @{ win = '#171122'; acc = '#A855C7'; hdr = '#9346B5' }
$THEME_IDEAL    = @{ win = '#241820'; acc = '#E07A9A'; hdr = '#D46689' }
$THEME_CRACK    = @{ win = '#201014'; acc = '#E62E45'; hdr = '#C9263B' }
$THEME_DAWN     = @{ win = '#19202B'; acc = '#E8B058'; hdr = '#D9A045' }

function Add-Dialogue {
    param(
        [string]$Key, [string]$Name, [string]$Speaker, [string]$Text,
        [string]$NextKey = '', [hashtable]$Theme = $THEME_REAL,
        [string]$Anim = 'None', [double]$X = 0, [double]$Y = 0,
        [string]$SecondarySprite = '', [float]$CharX = 438, [float]$SecX = 760,
        [string]$Weather = ''
    )
    $id = New-SceneId $Key
    $nameByKey[$Key] = $Name
    $scenes.Add(@{
        _key = $Key; _nextKey = $NextKey
        id = $id; name = $Name; characterAnimation = $Anim
        characterName = $Speaker; text = $Text
        headerColor = $Theme.hdr; windowColor = $Theme.win; windowAccentColor = $Theme.acc
        conditionVariable = ''; conditionOperator = '=='; conditionValue = ''
        targetSceneIfTrue = ''; targetSceneIfFalse = ''; targetSceneIfTrueId = ''; targetSceneIfFalseId = ''
        background = ''; characterSprite = ''; characterX = $CharX; characterY = 90
        secondaryCharacterSprite = $SecondarySprite; secondaryCharacterX = $SecX; secondaryCharacterY = 90
        weather = $Weather; music = ''
        puzzlePreset = ''; puzzleTitle = ''; puzzleConfig = ''; puzzleSecretVar = ''
        x = $X; y = $Y; nodeType = 'Dialogue'
        targetSceneName = ''; targetSceneId = ''; systemCommand = ''; luaScript = ''; choices = @()
    })
}

function Add-Choice {
    param(
        [string]$Key, [string]$Name, [string]$Speaker, [string]$Text,
        [array]$Options, [hashtable]$Theme = $THEME_REAL,
        [double]$X = 0, [double]$Y = 0, [string]$Weather = ''
    )
    $id = New-SceneId $Key
    $nameByKey[$Key] = $Name
    $scenes.Add(@{
        _key = $Key; _nextKey = ''; _choiceOptions = $Options
        id = $id; name = $Name; characterAnimation = 'None'
        characterName = $Speaker; text = $Text
        headerColor = '#D7A541'; windowColor = $Theme.win; windowAccentColor = $Theme.acc
        conditionVariable = ''; conditionOperator = '=='; conditionValue = ''
        targetSceneIfTrue = ''; targetSceneIfFalse = ''; targetSceneIfTrueId = ''; targetSceneIfFalseId = ''
        background = ''; characterSprite = ''; characterX = 438; characterY = 90
        secondaryCharacterSprite = ''; secondaryCharacterX = 820; secondaryCharacterY = 90
        weather = $Weather; music = ''
        puzzlePreset = ''; puzzleTitle = ''; puzzleConfig = ''; puzzleSecretVar = ''
        x = $X; y = $Y; nodeType = 'Choice'
        targetSceneName = ''; targetSceneId = ''; systemCommand = ''; luaScript = ''; choices = @()
    })
}

function Add-Action {
    param(
        [string]$Key, [string]$Name, [string]$Command, [string]$NextKey,
        [double]$X = 0, [double]$Y = 0
    )
    $id = New-SceneId $Key
    $nameByKey[$Key] = $Name
    $scenes.Add(@{
        _key = $Key; _nextKey = $NextKey
        id = $id; name = $Name; characterAnimation = 'None'
        characterName = ''; text = $Command
        headerColor = '#C93B7D'; windowColor = ''; windowAccentColor = ''
        conditionVariable = ''; conditionOperator = '=='; conditionValue = ''
        targetSceneIfTrue = ''; targetSceneIfFalse = ''; targetSceneIfTrueId = ''; targetSceneIfFalseId = ''
        background = ''; characterSprite = ''; characterX = 438; characterY = 90
        secondaryCharacterSprite = ''; secondaryCharacterX = 820; secondaryCharacterY = 90
        weather = ''; music = ''
        puzzlePreset = ''; puzzleTitle = ''; puzzleConfig = ''; puzzleSecretVar = ''
        x = $X; y = $Y; nodeType = 'Action'
        targetSceneName = ''; targetSceneId = ''; systemCommand = $Command; luaScript = ''; choices = @()
    })
}

function Add-Condition {
    param(
        [string]$Key, [string]$Name, [string]$Var, [string]$Op, [string]$Val,
        [string]$TrueKey, [string]$FalseKey, [double]$X = 0, [double]$Y = 0
    )
    $id = New-SceneId $Key
    $nameByKey[$Key] = $Name
    $scenes.Add(@{
        _key = $Key; _nextKey = ''; _trueKey = $TrueKey; _falseKey = $FalseKey
        id = $id; name = $Name; characterAnimation = 'None'
        characterName = ''; text = "$Var $Op $Val"
        headerColor = '#17A2B8'; windowColor = ''; windowAccentColor = ''
        conditionVariable = $Var; conditionOperator = $Op; conditionValue = $Val
        targetSceneIfTrue = ''; targetSceneIfFalse = ''; targetSceneIfTrueId = ''; targetSceneIfFalseId = ''
        background = ''; characterSprite = ''; characterX = 438; characterY = 90
        secondaryCharacterSprite = ''; secondaryCharacterX = 820; secondaryCharacterY = 90
        weather = ''; music = ''
        puzzlePreset = ''; puzzleTitle = ''; puzzleConfig = ''; puzzleSecretVar = ''
        x = $X; y = $Y; nodeType = 'Condition'
        targetSceneName = ''; targetSceneId = ''; systemCommand = ''; luaScript = ''; choices = @()
    })
}

function Add-Exploration {
    param(
        [string]$Key, [string]$Name, [string]$Preset, [string]$Title,
        [string]$NextKey, [string]$SecretVar = '', [string]$Accent = '#2E9E7A',
        [double]$X = 0, [double]$Y = 0
    )
    $id = New-SceneId $Key
    $nameByKey[$Key] = $Name
    $scenes.Add(@{
        _key = $Key; _nextKey = $NextKey
        id = $id; name = $Name; characterAnimation = 'None'
        characterName = ''; text = "2D исследование: $Title"
        headerColor = '#2E9E7A'; windowColor = ''; windowAccentColor = $Accent
        conditionVariable = ''; conditionOperator = '=='; conditionValue = ''
        targetSceneIfTrue = ''; targetSceneIfFalse = ''; targetSceneIfTrueId = ''; targetSceneIfFalseId = ''
        background = ''; characterSprite = ''; characterX = 438; characterY = 90
        secondaryCharacterSprite = ''; secondaryCharacterX = 820; secondaryCharacterY = 90
        weather = ''; music = ''
        puzzlePreset = $Preset; puzzleTitle = $Title; puzzleConfig = ''; puzzleSecretVar = $SecretVar
        x = $X; y = $Y; nodeType = 'Exploration'
        targetSceneName = ''; targetSceneId = ''; systemCommand = ''; luaScript = ''; choices = @()
    })
}

# ==============================================================================
# PROLOGUE — PART A: HOOK & QUIET SUBURBAN MORNING
# ==============================================================================
Add-Dialogue -Key 'p0_01' -Name 'Пролог 0.1: Звон стекла во сне' -Speaker '' `
    -Text 'Тонкий звон разбитого стекла вырывает Рена из вязкого сна. На секунду ему кажется, что он всё ещё не может пошевелиться — будто тело сковано сонным параличом, а над кроватью висят холодные зеркальные осколки.' `
    -NextKey 'p0_02' -Theme $THEME_FOG -Weather 'Shards' -X 60 -Y 80

Add-Dialogue -Key 'p0_02' -Name 'Пролог 0.2: Утро в префектуре' -Speaker 'Рен' `
    -Text 'Рен рывком садится, переводя дыхание. За окном — привычное пасмурное небо маленькой пригородной префектуры. За черепичными крышами темнеют сосновые холмы Туманной чащи.' `
    -NextKey 'p0_03_tv' -Theme $THEME_REAL -Weather 'None' -X 360 -Y 80

Add-Dialogue -Key 'p0_03_tv' -Name 'Пролог 0.3: Новости по телевизору' -Speaker '' `
    -Text 'На кухне негромко бубнит утренний выпуск новостей: «...полиция префектуры просит жителей воздержаться от прогулок у северного леса в тёмное время суток. Это уже пятый случай исчезновения за месяц...» Тётя молча убавляет звук и ставит на стол завтрак.' `
    -NextKey 'p0_note_forest' -Theme $THEME_REAL -X 660 -Y 80

Add-Action -Key 'p0_note_forest' -Name 'Блокнот: Туманная чаща' -Command 'NoteAdd: Туманная чаща | За месяц рядом с северным лесом пропали пять человек.' -NextKey 'p0_04_yuna' -X 960 -Y 80

Add-Dialogue -Key 'p0_04_yuna' -Name 'Пролог 0.4: Юна на кухне' -Speaker 'Юна' `
    -Text 'Напротив сидит пятнадцатилетняя Юна. Она машинально крутит на шее старый латунный ключ-кулон отца: «Рен-нии... Мне снова снились огоньки над лесом. И будто мама с папой звали меня по имени».' `
    -NextKey 'p0_note_yuna' -Theme $THEME_REAL -Anim 'FadeIn' -SecondarySprite 'Assets/char_ren.png' -CharX 180 -SecX 740 -X 1260 -Y 80

Add-Action -Key 'p0_note_yuna' -Name 'Блокнот: Юна (начало)' -Command 'NoteAdd: Юна | Младшая сестра (15 лет). Носит отцовский ключ-кулон и видит тревожные сны.' -NextKey 'p0_05_choice' -X 1560 -Y 80

Add-Choice -Key 'p0_05_choice' -Name 'Выбор 1: Реакция на сон Юны' -Speaker 'Рен' `
    -Text 'После аварии пять лет назад мы почти не произносим имена родителей вслух. Как ответить сестре?' `
    -Options @(
        @{ text = 'Успокоить её: «Это просто из-за новостей по телевизору. Не думай об этом»'; targetKey = 'p0_05a_calm' },
        @{ text = 'Нахмуриться: «Юна, хватит. Мы опаздываем в школу»'; targetKey = 'p0_05b_cold' }
    ) -Theme $THEME_REAL -X 1860 -Y 80

Add-Dialogue -Key 'p0_05a_calm' -Name 'Пролог 0.5А: Мягкий ответ' -Speaker 'Юна' `
    -Text 'Юна коротко улыбается и кивает, но её пальцы всё равно сжимают ключ чуть сильнее: «Наверное, ты прав, Рен-нии. Просто... он звучал так реально».' `
    -NextKey 'p0_06_street' -Theme $THEME_REAL -X 2160 -Y 10

Add-Dialogue -Key 'p0_05b_cold' -Name 'Пролог 0.5Б: Холодный ответ' -Speaker 'Юна' `
    -Text 'Юна опускает взгляд в чашку и тихо смеётся — тем самым нервным смешком, за которым всегда прячет обиду: «Прости. Пойдём».' `
    -NextKey 'p0_06_street' -Theme $THEME_REAL -X 2160 -Y 160

# ==============================================================================
# PROLOGUE — PART B: JAPANESE SCHOOL COURTYARD (2 CHARACTERS + FOG)
# ==============================================================================
Add-Dialogue -Key 'p0_06_street' -Name 'Пролог 0.6: Листовки по дороге' -Speaker '' `
    -Text 'По дороге к старшей школе Рен проходит мимо доски объявлений у станции. Поверх старых афиш приклеены выцветшие листовки с фотографиями пропавших — среди них старшеклассник Сато и девочка из средней школы, пропавшая два года назад.' `
    -NextKey 'p0_07_courtyard' -Theme $THEME_FOG -Weather 'Fog' -X 60 -Y 420

Add-Dialogue -Key 'p0_07_courtyard' -Name 'Пролог 0.7: Японский школьный двор' -Speaker '' `
    -Text 'Во дворе школы тихо — мокрый асфальт пахнет дождём, ученики молча ставят велосипеды под навес. Лишь у входа двое старшеклассниц переглядываются, шепчут что-то про «северную тропу» и тут же замолкают, заметив Рена.' `
    -NextKey 'p0_08_friends' -Theme $THEME_REAL -X 360 -Y 420

Add-Dialogue -Key 'p0_08_friends' -Name 'Пролог 0.8: Хиро и Мика во дворе' -Speaker 'Хиро' `
    -Text 'У входа Рена догоняют Хиро и Мика. Никто не поднимает тему пропаж вслух — в маленьком городке к тревожному фону уже привыкли. «Опять не спал, Асаи? Выглядишь так, будто всю ночь учил историю», — усмехается Хиро.' `
    -NextKey 'p0_note_hiro' -Theme $THEME_REAL -Anim 'SlideLeft' -SecondarySprite 'Assets/char_mika.png' -CharX 180 -SecX 740 -X 660 -Y 420

Add-Action -Key 'p0_note_hiro' -Name 'Блокнот: Хиро' -Command 'NoteAdd: Хиро | Лучший друг с начальной школы. Всегда старается разрядить обстановку.' -NextKey 'p0_09_mika' -X 960 -Y 420

Add-Dialogue -Key 'p0_09_mika' -Name 'Пролог 0.9: Недосказанность' -Speaker 'Мика' `
    -Text 'Мика бросает короткий взгляд на туман над сосновыми холмами за оградой школы: «Мой старший брат сказал не ходить сегодня домой короткой дорогой. Ты тоже проводи Юну пораньше, ладно?» Звенит звонок на первый урок.' `
    -NextKey 'p0_10_evening' -Theme $THEME_REAL -SecondarySprite 'Assets/char_hiro.png' -CharX 740 -SecX 180 -X 1260 -Y 420

# ==============================================================================
# PROLOGUE — PART C: EVENING + 2D EXPLORATION #1 (YUNA'S ROOM)
# ==============================================================================
Add-Dialogue -Key 'p0_10_evening' -Name 'Пролог 10: Вечер дома под дождём' -Speaker '' `
    -Text 'Вечер. За окном шумит холодный дождь. Из комнаты Юны слышен быстрый шорох карандаша. Принеся ей тёплый чай, Рен замирает на пороге: весь стол завален рисунками парящих осколков стекла.' `
    -NextKey 'p0_11_yuna_talk' -Theme $THEME_REAL -Weather 'Rain' -X 60 -Y 780

Add-Dialogue -Key 'p0_11_yuna_talk' -Name 'Пролог 11: Разговор о рисунках' -Speaker 'Юна' `
    -Text 'Юна не отрывается от листа: «Я должна успеть всё нарисовать, Рен-нии. Иначе забуду. В стекле видно всё, что мы потеряли... Он говорит, что память можно вернуть».' `
    -NextKey 'p0_12_ren_warn' -Theme $THEME_FOG -Anim 'FadeIn' -SecondarySprite 'Assets/char_ren.png' -CharX 180 -SecX 740 -X 360 -Y 780

Add-Dialogue -Key 'p0_12_ren_warn' -Name 'Пролог 12: Осмотр комнаты (вступление в 2D)' -Speaker 'Рен' `
    -Text 'Юна уходит умываться, оставив дверь приоткрытой. Тревога не отпускает: надо осмотреть её комнату, проверить рисунки и забрать ключ-кулон, пока она не наделала глупостей.' `
    -NextKey 'p0_13_explore_room' -Theme $THEME_REAL -X 660 -Y 780

Add-Exploration -Key 'p0_13_explore_room' -Name '2D Головоломка #1: Комната Юны' -Preset 'yuna_room' `
    -Title 'Комната Юны — Найди улики' -NextKey 'p0_13_cond_mio' -SecretVar 'HasMioDrawing' -Accent '#4A90B8' -X 960 -Y 780

Add-Condition -Key 'p0_13_cond_mio' -Name 'Условие: Нашёл секретный портрет Мио?' -Var 'HasMioDrawing' -Op '>=' -Val '1' `
    -TrueKey 'p0_13a_shard' -FalseKey 'p0_14_night' -X 1260 -Y 780

Add-Action -Key 'p0_13a_shard' -Name 'Осколок #0 (секрет комнаты)' -Command 'SetVar: Shards + 1' -NextKey 'p0_13a_note' -X 1560 -Y 700
Add-Action -Key 'p0_13a_note' -Name 'Блокнот: Мио (найден портрет)' -Command 'NoteAdd: Мио | Незнакомая девочка с портрета, спрятанного за кроватью Юны. Пропала два года назад.' -NextKey 'p0_13a_ach' -X 1860 -Y 700
Add-Action -Key 'p0_13a_ach' -Name 'Достижение: Внимательный взгляд' -Command 'Achievement: ach_room_secret | Внимательный взгляд | Найти секретный портрет Мио при 2D-осмотре комнаты Юны.' -NextKey 'p0_14_night' -X 2160 -Y 700

# ==============================================================================
# PROLOGUE — PART D: SLEEP PARALYSIS, PANIC ATTACK & SUSPICION
# ==============================================================================
Add-Dialogue -Key 'p0_14_night' -Name 'Пролог 14: Сонный паралич' -Speaker '' `
    -Text 'Глубокая ночь. Рен открывает глаза — или ему только кажется, что он проснулся. Тело не слушается. Воздух в комнате становится ледяным, а в коридоре щёлкает замок входной двери.' `
    -NextKey 'p0_15_panic_fx' -Theme $THEME_FOG -Weather 'Fog' -X 60 -Y 1140

Add-Action -Key 'p0_15_panic_fx' -Name 'Эффект: Паническая атака' -Command 'Shake: 0.9' -NextKey 'p0_15_sfx' -X 360 -Y 1140
Add-Action -Key 'p0_15_sfx' -Name 'Звук: Сердцебиение' -Command 'PlaySound: Assets/Audio/sfx_heartbeat.wav' -NextKey 'p0_15_panic' -X 510 -Y 1140

Add-Dialogue -Key 'p0_15_panic' -Name 'Пролог 15: Паника в пижаме' -Speaker 'Рен' `
    -Text 'Сердце колотится где-то в горле, не хватает воздуха. Комната Юны пуста! Не успев даже обуться или переодеться, прямо в пижаме Рен вылетает на сырую улицу в плотный молочный туман.' `
    -NextKey 'p0_16_chase' -Theme $THEME_FOG -Weather 'Fireflies' -X 660 -Y 1140

Add-Dialogue -Key 'p0_16_chase' -Name 'Пролог 16: Погоня у северного леса' -Speaker '' `
    -Text 'Впереди, среди голубых светлячков, белеет силуэт Юны. Рен бежит за ней изо всех сил, срывает голос — но чем быстрее он бежит, тем дальше она уходит вглубь Туманной чащи.' `
    -NextKey 'p0_17_branch_fx' -Theme $THEME_FOG -X 960 -Y 1140

Add-Action -Key 'p0_17_branch_fx' -Name 'Эффект: Удар ветки' -Command 'Flash: #E62E45' -NextKey 'p0_17_branch' -X 1260 -Y 1140

Add-Dialogue -Key 'p0_17_branch' -Name 'Пролог 17: Тень или ветка?' -Speaker '' `
    -Text 'Из темноты наперерез бросается чёрная когтистая тень — или это просто низкая сосновая ветка? Резкий удар в висок, звон разбитого стекла в ушах... и мир гаснет.' `
    -NextKey 'p0_18_ach' -Theme $THEME_CRACK -X 1560 -Y 1140

Add-Action -Key 'p0_18_ach' -Name 'Достижение: Ложное пробуждение' -Command 'Achievement: ach_prologue | Ложное пробуждение | Пережить первую ночь у Туманной чащи.' -NextKey 'p0_19_found' -X 1860 -Y 1140

Add-Dialogue -Key 'p0_19_found' -Name 'Пролог 19: Подозреваемый' -Speaker '' `
    -Text 'Рен приходит в себя утром на скамейке у полицейской машины — в грязной пижаме, с ссадиной на лбу. Его нашёл местный почтальон без сознания на самой границе леса. Юны нигде нет.' `
    -NextKey 'p0_note_suspect' -Theme $THEME_REAL -Weather 'None' -X 2160 -Y 1140

Add-Action -Key 'p0_note_suspect' -Name 'Блокнот: Подозрение на Рена' -Command 'NoteAdd: Рен | Найден без сознания у леса в ночь исчезновения Юны. Соседи и полиция подозревают его.' -NextKey 'p0_20_whispers' -X 2460 -Y 1140

Add-Dialogue -Key 'p0_20_whispers' -Name 'Пролог 20: Шёпот за спиной' -Speaker '' `
    -Text 'На следующий день во дворе школы всё меняется. Одноклассники отводят глаза и замолкают, когда Рен проходит мимо. «Слышал? Его нашли прямо у леса... Может, он сам её туда увёл?» Шёпот бьёт по вискам сильнее любого крика.' `
    -NextKey 'p0_21_friends_real' -Theme $THEME_CRACK -Weather 'Rain' -X 2760 -Y 1140

Add-Dialogue -Key 'p0_21_friends_real' -Name 'Пролог 21: Настоящий разговор с друзьями' -Speaker 'Хиро' `
    -Text 'Впервые за всё время Хиро и Мика подходят к нему без шуток. Хиро говорит вполголоса: «Рен... это правда про Юну? Полиция ничего не говорит, но все шепчутся про лес и про пятого пропавшего. Скажи нам честно — что ты там видел?»' `
    -NextKey 'p0_22_choice_friends' -Theme $THEME_REAL -SecondarySprite 'Assets/char_mika.png' -CharX 180 -SecX 740 -X 3060 -Y 1140

Add-Choice -Key 'p0_22_choice_friends' -Name 'Выбор 2: Довериться друзьям или закрыться?' -Speaker 'Рен' `
    -Text 'В голове шумит от недосыпа и чужих взглядов. Они искренне хотят помочь — или тоже проверяют меня?' `
    -Options @(
        @{ text = 'Рассказать про сны Юны, светлячков и пропавшую тетрадь'; targetKey = 'p0_22a_trust' },
        @{ text = 'Огрызнуться: «Вы тоже думаете, что это я?! Оставьте меня в покое!»'; targetKey = 'p0_22b_paranoia' }
    ) -Theme $THEME_REAL -X 3360 -Y 1140

Add-Action -Key 'p0_22a_trust' -Name 'Флаг: Рассказал друзьям' -Command 'SetVar: ToldFriends = 1' -NextKey 'p0_22a_text' -X 3660 -Y 1060
Add-Dialogue -Key 'p0_22a_text' -Name 'Пролог 22А: Союзники' -Speaker 'Мика' `
    -Text 'Мика сжимает губы: «Мы не верим в эти сплетни, Рен. Если полиция застряла — мы поможем тебе проверить старые дела о пропавших. Только не ходи в лес один, ладно?»' `
    -NextKey 'c1_00_autosave' -Theme $THEME_REAL -SecondarySprite 'Assets/char_hiro.png' -CharX 740 -SecX 180 -X 3960 -Y 1060

Add-Action -Key 'p0_22b_paranoia' -Name 'Паранойя +1' -Command 'SetVar: Paranoia + 1' -NextKey 'p0_22b_text' -X 3660 -Y 1220
Add-Dialogue -Key 'p0_22b_text' -Name 'Пролог 22Б: Изоляция' -Speaker 'Рен' `
    -Text 'Хиро растерянно отступает на шаг. Рен разворачивается и уходит. Вокруг слишком много глаз. Никому нельзя верить — даже тем, кого считал друзьями.' `
    -NextKey 'c1_00_autosave' -Theme $THEME_CRACK -X 3960 -Y 1220

# ==============================================================================
# CHAPTER 1: AUTOSAVE + TRIGGER #1 + GLASS ARCHIVE + 2D EXPLORATION #2 (SHRINE)
# ==============================================================================
Add-Action -Key 'c1_00_autosave' -Name 'Автосохранение: Глава 1' -Command 'AutoSave' -NextKey 'c1_01_trigger' -X 60 -Y 1580

Add-Dialogue -Key 'c1_01_trigger' -Name 'Глава 1.1: Триггер #1 (Ключ-кулон)' -Speaker '' `
    -Text 'Дома, на подушке Юны, Рен находит её латунный ключ-кулон и записку: «Найди меня в осколках, пока память не стала реальностью». Едва пальцы сжимают холодный металл — в ушах снова звенит бьющееся стекло!' `
    -NextKey 'c1_02_fx' -Theme $THEME_FOG -Weather 'None' -X 300 -Y 1580

Add-Action -Key 'c1_02_fx' -Name 'Эффект: Переход в Осколки' -Command 'Flash: #A855C7' -NextKey 'c1_02_sfx' -X 540 -Y 1580
Add-Action -Key 'c1_02_sfx' -Name 'Звук: Разбитое стекло' -Command 'PlaySound: Assets/Audio/sfx_glass.wav' -NextKey 'c1_02_archive' -X 720 -Y 1580

Add-Dialogue -Key 'c1_02_archive' -Name 'Глава 1.2: Стеклянный Архив' -Speaker '' `
    -Text 'Стены комнаты рассыпаются серебряной пылью. Рен стоит в бездонном фиолетовом пространстве: вокруг парят десятки острых осколков стекла, и в каждом — чужое воспоминание, оставленное здесь ради покоя.' `
    -NextKey 'c1_03_keeper' -Theme $THEME_ARCHIVE -Weather 'Shards' -X 960 -Y 1580

Add-Dialogue -Key 'c1_03_keeper' -Name 'Глава 1.3: Хранитель Архива' -Speaker 'Хранитель' `
    -Text 'Из крупнейшего зеркального осколка выходит точная копия самого Рена — но с абсолютно чёрными белками глаз: «Добро пожаловать в Осколки Прошлого. Твоя сестра сама принесла сюда свою боль. Хочешь вернуть её? Собери Осколки Правды... и заплати своими воспоминаниями».' `
    -NextKey 'c1_note_keeper' -Theme $THEME_ARCHIVE -Anim 'FadeIn' -SecondarySprite 'Assets/char_ren.png' -CharX 740 -SecX 160 -X 1260 -Y 1580

Add-Action -Key 'c1_note_keeper' -Name 'Блокнот: Хранитель' -Command 'NoteAdd: Хранитель | Двойник Рена с чёрными глазами. Хранит забытые воспоминания в осколках стекла.' -NextKey 'c1_04_explore_shrine' -X 1560 -Y 1580

Add-Exploration -Key 'c1_04_explore_shrine' -Name '2D Головоломка #2: Святилище чащи' -Preset 'misty_shrine' `
    -Title 'Туманная чаща — Осколки у святилища' -NextKey 'c1_04_cond_mio' -SecretVar 'ShrineSecret' -Accent '#4A90B8' -X 1860 -Y 1580

# Пропускаемый персонаж: Мио появляется только если Рен нашёл её портрет в 2D-комнате Юны!
Add-Condition -Key 'c1_04_cond_mio' -Name 'Условие: Встреча с Мио (пропускаемый персонаж)' -Var 'HasMioDrawing' -Op '>=' -Val '1' `
    -TrueKey 'c1_05_mio_meet' -FalseKey 'c1_05_skip_mio' -X 2160 -Y 1580

Add-Dialogue -Key 'c1_05_mio_meet' -Name 'Глава 1.5А: Встреча с Мио' -Speaker 'Мио' `
    -Text 'Портрет из комнаты Юны вспыхивает бледным светом. У святилища появляется полупрозрачная девочка в старой школьной форме: «Ты нашёл мой портрет... Меня звали Мио. Не верь Хранителю! Юна не теряла память — она сама спрятала её от боли!»' `
    -NextKey 'c1_05_mio_cross' -Theme $THEME_FOG -Anim 'SlideRight' -Weather 'Fireflies' -X 2460 -Y 1480

Add-Action -Key 'c1_05_mio_cross' -Name 'Блокнот: Зачеркнуть ложь о Юне' -Command 'NoteCross: Юна | Носит отцовский ключ-кулон' -NextKey 'c1_05_mio_add' -X 2760 -Y 1480
Add-Action -Key 'c1_05_mio_add' -Name 'Блокнот: Правда о Юне от Мио' -Command 'NoteAdd: Юна | Не теряла память — сама спрятала воспоминания в Архиве, чтобы убежать от боли.' -NextKey 'c1_05_mio_trust' -X 3060 -Y 1480
Add-Action -Key 'c1_05_mio_trust' -Name 'Доверие Мио +1' -Command 'SetVar: MioTrust + 1' -NextKey 'c1_06_puzzle' -X 3360 -Y 1480

Add-Dialogue -Key 'c1_05_skip_mio' -Name 'Глава 1.5Б: Пустая тропа (Мио пропущена)' -Speaker '' `
    -Text 'Между стеклянными осколками мелькает чей-то тонкий силуэт в школьной форме — но без портрета из комнаты Юны он мгновенно растворяется в тумане. Рен остаётся один на один с тишиной.' `
    -NextKey 'c1_06_puzzle' -Theme $THEME_FOG -Weather 'Fog' -X 2460 -Y 1680

# Детективная загадка #1
Add-Choice -Key 'c1_06_puzzle' -Name 'Загадка #1: Открыть первый Осколок' -Speaker 'Хранитель' `
    -Text 'Перед Реном парит запечатанный Осколок #1. Чтобы открыть его, нужно назвать то, что связывало Юну с этим местом до её исчезновения (подсказка — в Блокноте [N]):' `
    -Options @(
        @{ text = '«Отцовский латунный ключ-кулон и её рисунки осколков»'; targetKey = 'c1_06a_right' },
        @{ text = '«Полицейская сводка о пропавшем старшекласснике»'; targetKey = 'c1_06b_wrong' }
    ) -Theme $THEME_ARCHIVE -Weather 'Shards' -X 3660 -Y 1580

Add-Action -Key 'c1_06a_right' -Name 'Осколок #1 открыт' -Command 'SetVar: Shards + 1' -NextKey 'c1_06a_ach' -X 3960 -Y 1480
Add-Action -Key 'c1_06a_ach' -Name 'Достижение: Первый осколок' -Command 'Achievement: ach_shard1 | Первый осколок | Разгадать первую загадку стеклянного Архива.' -NextKey 'c1_07_sac1' -X 4260 -Y 1480

Add-Action -Key 'c1_06b_wrong' -Name 'Ошибка: Паранойя +1' -Command 'SetVar: Paranoia + 1' -NextKey 'c1_06b_text' -X 3960 -Y 1680
Add-Dialogue -Key 'c1_06b_text' -Name 'Глава 1.6Б: Трещина сомнения' -Speaker 'Хранитель' `
    -Text 'Осколок темнеет и обжигает пальцы холодом: «Неверно. Ты путаешь чужие сплетни с памятью сестры». В голове усиливается тревожный шум.' `
    -NextKey 'c1_07_sac1' -Theme $THEME_CRACK -X 4260 -Y 1680

# Жертва #1
Add-Choice -Key 'c1_07_sac1' -Name 'Выбор 3: Жертва #1 (Цена прохода)' -Speaker 'Хранитель' `
    -Text 'Путь к следующему Осколку закрыт. Хранитель протягивает руку: «Отдай воспоминание о дружбе с Хиро — или взломай замок Ключом, выдержав боль?»' `
    -Options @(
        @{ text = 'Отдать воспоминание о дружбе с Хиро ради лёгкого прохода'; targetKey = 'c1_07a_sac' },
        @{ text = 'Отказаться от сделки и силой повернуть Ключ'; targetKey = 'c1_07b_resist' }
    ) -Theme $THEME_ARCHIVE -X 4560 -Y 1580

Add-Action -Key 'c1_07a_sac' -Name 'Жертва +1' -Command 'SetVar: Sacrifices + 1' -NextKey 'c1_07a_hiro' -X 4860 -Y 1480
Add-Action -Key 'c1_07a_hiro' -Name 'Флаг: LostHiro = 1' -Command 'SetVar: LostHiro = 1' -NextKey 'c1_07a_cross' -X 5160 -Y 1480
Add-Action -Key 'c1_07a_cross' -Name 'Блокнот: Зачеркнуть Хиро' -Command 'NoteCross: Хиро | Лучший друг с начальной школы' -NextKey 'c2_00_autosave' -X 5460 -Y 1480

Add-Action -Key 'c1_07b_resist' -Name 'Эффект: Отдача ключа' -Command 'Shake: 0.8' -NextKey 'c2_00_autosave' -X 4860 -Y 1680

# ==============================================================================
# INTERLUDE & CHAPTER 2: AUTOSAVE + BROKEN REALITY + TRIGGER #2
# ==============================================================================
Add-Action -Key 'c2_00_autosave' -Name 'Автосохранение: Глава 2' -Command 'AutoSave' -NextKey 'int_01_cond' -X 60 -Y 2050

Add-Condition -Key 'int_01_cond' -Name 'Условие: Потерял память о Хиро?' -Var 'LostHiro' -Op '==' -Val '1' `
    -TrueKey 'int_02a_lost' -FalseKey 'int_02b_ok' -X 360 -Y 2050

Add-Dialogue -Key 'int_02a_lost' -Name 'Интерлюдия А: Чужой друг' -Speaker 'Хиро' `
    -Text 'Рен выныривает в реальность во дворе школы. Мимо проходит Хиро — и холодно кивает: «Извините, Асаи-сан, вы уронили тетрадь». В его глазах нет ни капли узнавания. Сделка с Архивом стёрла их дружбу взаправду.' `
    -NextKey 'int_02a_par' -Theme $THEME_CRACK -Weather 'Rain' -X 660 -Y 1960
Add-Action -Key 'int_02a_par' -Name 'Паранойя +1 (Хиро забыл)' -Command 'SetVar: Paranoia + 1' -NextKey 'c2_01_trigger2' -X 960 -Y 1960

Add-Dialogue -Key 'int_02b_ok' -Name 'Интерлюдия Б: Поддержка из реальности' -Speaker 'Хиро' `
    -Text 'Рен приходит в себя на скамейке. В кармане вибрирует телефон — сообщение от Хиро: «Рен, держись! Я нашёл старую заметку про ту пропавшую девочку, не сдавайся!» Память о друге осталась целой.' `
    -NextKey 'c2_01_trigger2' -Theme $THEME_REAL -Weather 'None' -X 660 -Y 2140

Add-Dialogue -Key 'c2_01_trigger2' -Name 'Глава 2.1: Триггер #2 (Выцветшее фото)' -Speaker '' `
    -Text 'Дома на столе лежит семейная фотография пятилетней давности — но лица родителей на ней смазаны, будто смыты водой. Рен касается стекла рамки, и оно мгновенно раскалывается, утягивая его во второй Осколок.' `
    -NextKey 'c2_02_ideal' -Theme $THEME_IDEAL -Weather 'Shards' -X 1260 -Y 2050

Add-Dialogue -Key 'c2_02_ideal' -Name 'Глава 2.2: Идеальная гостиная Юны' -Speaker 'Юна' `
    -Text 'Тёплый свет, запах свежей выпечки. Юна смеётся за столом рядом с улыбающимися, но пугающе неподвижными «родителями». «Садись, у нас сегодня вишнёвый пирог!» — говорит «мама» монотонным голосом. Юна смотрит на Рена вежливо — и не узнаёт брата.' `
    -NextKey 'c2_03_puzzle2' -Theme $THEME_IDEAL -Anim 'FadeIn' -SecondarySprite 'Assets/char_ren.png' -CharX 740 -SecX 160 -Weather 'None' -X 1560 -Y 2050

Add-Choice -Key 'c2_03_puzzle2' -Name 'Загадка #2: Разрушить иллюзию' -Speaker 'Рен' `
    -Text 'Что-то в этой идеальной сцене не так. Как доказать Юне, что этот мир — подделка?' `
    -Options @(
        @{ text = '«Мама никогда не пекла вишнёвый пирог — у отца была аллергия на вишню!»'; targetKey = 'c2_03a_crack' },
        @{ text = 'Попытаться силой увести Юну из-за стола'; targetKey = 'c2_03b_fail' }
    ) -Theme $THEME_IDEAL -X 1860 -Y 2050

Add-Action -Key 'c2_03a_crack' -Name 'Эффект: Трещина по пирогу' -Command 'Flash: #E62E45' -NextKey 'c2_03a_sfx' -X 2160 -Y 1960
Add-Action -Key 'c2_03a_sfx' -Name 'Звук: Трещина стекла' -Command 'PlaySound: Assets/Audio/sfx_glass.wav' -NextKey 'c2_03a_shard' -X 2340 -Y 1960
Add-Action -Key 'c2_03a_shard' -Name 'Осколок #2 открыт' -Command 'SetVar: Shards + 1' -NextKey 'c2_03a_ach' -X 2540 -Y 1960
Add-Action -Key 'c2_03a_ach' -Name 'Достижение: Трещина иллюзии' -Command 'Achievement: ach_shard2 | Трещина иллюзии | Разоблачить фальшивый мир Юны.' -NextKey 'c2_04_yuna_cry' -X 2820 -Y 1960

Add-Action -Key 'c2_03b_fail' -Name 'Паранойя +1 (Иллюзия давит)' -Command 'SetVar: Paranoia + 1' -NextKey 'c2_04_yuna_cry' -X 2160 -Y 2140

Add-Dialogue -Key 'c2_04_yuna_cry' -Name 'Глава 2.4: Слёзы Юны' -Speaker 'Юна' `
    -Text 'По пирогу со звоном ползёт чёрная трещина. «Родители» застывают как фарфоровые манекены. Юна сжимает виски: «Замолчи, Рен-нии!.. Зачем ты возвращаешь меня туда, где их нет?!»' `
    -NextKey 'c2_05_sac2' -Theme $THEME_CRACK -Weather 'Shards' -X 3120 -Y 2050

Add-Choice -Key 'c2_05_sac2' -Name 'Выбор 4: Жертва #2' -Speaker 'Хранитель' `
    -Text 'Осколок начинает рушиться. «Отдай воспоминание о голосе матери — или отдай Юне её Ключ, чтобы она вспомнила тебя?»' `
    -Options @(
        @{ text = 'Пожертвовать памятью о матери ради спасения прохода'; targetKey = 'c2_05a_sac' },
        @{ text = 'Сохранить память и вложить Ключ в ладонь Юны'; targetKey = 'c2_05b_key' }
    ) -Theme $THEME_CRACK -X 3420 -Y 2050

Add-Action -Key 'c2_05a_sac' -Name 'Жертва +1 (Мать)' -Command 'SetVar: Sacrifices + 1' -NextKey 'c3_00_autosave' -X 3720 -Y 1960
Add-Action -Key 'c2_05b_key' -Name 'Осколок #3: Узнавание' -Command 'SetVar: Shards + 1' -NextKey 'c2_05b_text' -X 3720 -Y 2140
Add-Dialogue -Key 'c2_05b_text' -Name 'Глава 2.5Б: Юна вспоминает' -Speaker 'Юна' `
    -Text 'На запястье Юны снова проявляется старый шрам от ожога. Она смотрит на брата живыми глазами: «Рен-нии... Я вспомнила. Пожалуйста, не оставляй меня здесь...» (Собрано Осколков: {Shards})' `
    -NextKey 'c3_00_autosave' -Theme $THEME_FLASH -SecondarySprite 'Assets/char_ren.png' -CharX 740 -SecX 160 -X 4020 -Y 2140

# ==============================================================================
# CHAPTER 3: AUTOSAVE + 2D EXPLORATION #3 (MIRROR ORDER PUZZLE) + 4 ENDINGS
# ==============================================================================
Add-Action -Key 'c3_00_autosave' -Name 'Автосохранение: Глава 3' -Command 'AutoSave' -NextKey 'c3_00_explore_lab' -X 60 -Y 2550

Add-Exploration -Key 'c3_00_explore_lab' -Name '2D Головоломка #3: Зал зеркал' -Preset 'glass_labyrinth' `
    -Title 'Стеклянный Архив — Хронология памяти' -NextKey 'c3_01_heart' -SecretVar 'PlaqueRead' -Accent '#A855C7' -X 360 -Y 2550

Add-Dialogue -Key 'c3_01_heart' -Name 'Глава 3.1: Триггер #3 (Зеркало Вины)' -Speaker '' `
    -Text 'Сердце Архива. Тысячи стеклянных осколков образуют гигантскую воронку вокруг застывшей под дождём машины. Хранитель указывает на разбитое лобовое стекло: «Ты винишь меня, Рен. Но ты сам позвал Архив — потому что считаешь, что в той аварии виноват ты».' `
    -NextKey 'c3_note_guilt' -Theme $THEME_ARCHIVE -Weather 'Rain' -X 660 -Y 2550

Add-Action -Key 'c3_note_guilt' -Name 'Блокнот: Вина Рена' -Command 'NoteAdd: Рен | Считает себя виновным в гибели родителей пять лет назад.' -NextKey 'c3_02_cond_secret' -X 960 -Y 2550

Add-Condition -Key 'c3_02_cond_secret' -Name 'Условие: Истина от Мио (Shards>=3)' -Var 'Shards' -Op '>=' -Val '3' `
    -TrueKey 'c3_03_truth_mio' -FalseKey 'c3_04_final_choice' -X 1260 -Y 2550

Add-Dialogue -Key 'c3_03_truth_mio' -Name 'Глава 3.3: Секрет Осколков' -Speaker 'Мио' `
    -Text 'Все Осколки складываются в целое зеркало. Мио касается стекла: «Посмотри без страха, Рен. Встречный грузовик вылетел на вашу полосу раньше, чем ты сказал хоть слово. Отец спас вас. Твоей вины никогда не было».' `
    -NextKey 'c3_03_cross_guilt' -Theme $THEME_DAWN -Weather 'Fireflies' -X 1560 -Y 2420

Add-Action -Key 'c3_03_cross_guilt' -Name 'Блокнот: Зачеркнуть вину' -Command 'NoteCross: Рен | Считает себя виновным' -NextKey 'c3_04_final_choice' -X 1860 -Y 2420

Add-Choice -Key 'c3_04_final_choice' -Name 'ФИНАЛЬНЫЙ ВЫБОР: Судьба Осколков' -Speaker 'Хранитель' `
    -Text 'Стеклянный зал дрожит (Осколков: {Shards}, Жертв: {Sacrifices}, Паранойя: {Paranoia}). «Выбирай, Рен Асаи. Что ты сделаешь с правдой?»' `
    -Options @(
        @{ text = 'Принять правду и разбить стеклянный Архив'; targetKey = 'end_check_paranoia' },
        @{ text = 'Отдать своё имя Хранителю ради вечного покоя Юны'; targetKey = 'end_sleep_1' }
    ) -Theme $THEME_ARCHIVE -Weather 'Shards' -X 2160 -Y 2550

Add-Condition -Key 'end_check_paranoia' -Name 'Проверка: Сломался от паранойи?' -Var 'Paranoia' -Op '>=' -Val '2' `
    -TrueKey 'end_paranoia_1' -FalseKey 'end_check_dawn' -X 2460 -Y 2460

Add-Condition -Key 'end_check_dawn' -Name 'Проверка: Истинный финал (Shards>=3)?' -Var 'Shards' -Op '>=' -Val '3' `
    -TrueKey 'end_check_sac' -FalseKey 'end_real_fx' -X 2760 -Y 2520

Add-Condition -Key 'end_check_sac' -Name 'Проверка: Мало жертв (Sacrifices<=1)?' -Var 'Sacrifices' -Op '<=' -Val '1' `
    -TrueKey 'end_dawn_fx' -FalseKey 'end_real_fx' -X 3060 -Y 2440

# ENDING 1: REALITY
Add-Action -Key 'end_real_fx' -Name 'Эффект: Крушение Архива' -Command 'Shake: 1.2' -NextKey 'end_real_ach' -X 3360 -Y 2580
Add-Action -Key 'end_real_ach' -Name 'Достижение: Концовка «Реальность»' -Command 'Achievement: ach_end_real | Концовка 1/4: Реальность | Принять боль и вернуться домой с сестрой.' -NextKey 'end_real_1' -X 3660 -Y 2580
Add-Dialogue -Key 'end_real_1' -Name 'Эпилог 1: Реальность' -Speaker '' `
    -Text 'Стеклянные осколки рассыпаются тёплым светом. Утром Рен и Юна приходят в себя на опушке Туманной чащи — продрогшие, но живые и вместе. С Рена снимают все подозрения. Боль прошлого остаётся, но теперь они переживут её вдвоём. [КОНЦОВКА 1 ИЗ 4: РЕАЛЬНОСТЬ]' `
    -NextKey '' -Theme $THEME_REAL -Weather 'None' -X 3960 -Y 2580

# ENDING 2: SLEEP
Add-Action -Key 'end_sleep_1' -Name 'Достижение: Концовка «Сон»' -Command 'Achievement: ach_end_sleep | Концовка 2/4: Сон | Стать новым Хранителем ради покоя Юны.' -NextKey 'end_sleep_2' -X 2460 -Y 2760
Add-Dialogue -Key 'end_sleep_2' -Name 'Эпилог 2: Новый Хранитель' -Speaker '' `
    -Text 'Рен вписывает собственное имя в зеркальный осколок. В идеальной гостиной Юна счастливо смеётся рядом с «родителями», больше не помня брата. А среди парящего стекла остаётся стоять новый безликий Хранитель. [КОНЦОВКА 2 ИЗ 4: СОН]' `
    -NextKey '' -Theme $THEME_ARCHIVE -Weather 'Shards' -X 2760 -Y 2760

# ENDING 3: TRUE DAWN
Add-Action -Key 'end_dawn_fx' -Name 'Эффект: Рассвет' -Command 'Flash: #E8B058' -NextKey 'end_dawn_ach' -X 3360 -Y 2360
Add-Action -Key 'end_dawn_ach' -Name 'Достижение: Истинная концовка' -Command 'Achievement: ach_end_dawn | Концовка 3/4: Рассвет | Собрать Осколки, спасти Мио и разрушить проклятие.' -NextKey 'end_dawn_1' -X 3660 -Y 2360
Add-Dialogue -Key 'end_dawn_1' -Name 'Эпилог 3: Рассвет (Истинная)' -Speaker '' `
    -Text 'Над сосновыми холмами встаёт чистое солнце. У выхода из леса Рена и Юну встречают Хиро и Мика, а чуть поодаль — живая и спасённая Мио, впервые за два года увидевшая настоящее небо. Проклятие Осколков разрушено навсегда. [ИСТИННАЯ КОНЦОВКА 3 ИЗ 4: РАССВЕТ]' `
    -NextKey '' -Theme $THEME_DAWN -Weather 'Fireflies' -X 3960 -Y 2360

# ENDING 4: PARANOIA / SUSPECT
Add-Action -Key 'end_paranoia_1' -Name 'Достижение: Концовка «Паранойя»' -Command 'Achievement: ach_end_paranoia | Концовка 4/4: Подозреваемый | Потерять границу между сном и реальностью.' -NextKey 'end_paranoia_2' -X 2760 -Y 2300
Add-Dialogue -Key 'end_paranoia_2' -Name 'Эпилог 4: Подозреваемый (Паранойя)' -Speaker '' `
    -Text 'Рен пытается разбить зеркало — но вместо стекла его кулак бьёт в белую стену палаты. За дверью слышны тихие голоса инспектора и врача: «Он всё твердит про какой-то стеклянный архив...» Рен смотрит на свои ладони и уже сам не уверен: существовал ли Архив, или он действительно сошёл с ума? [КОНЦОВКА 4 ИЗ 4: ПОДОЗРЕВАЕМЫЙ]' `
    -NextKey '' -Theme $THEME_CRACK -Weather 'Rain' -X 3060 -Y 2300

# Назначаем фоны, CG-арт, музыку и спрайты
foreach ($scene in $scenes) {
    if ($scene.nodeType -eq 'Dialogue' -or $scene.nodeType -eq 'Choice') {
        $k = $scene._key
        $bg = 'Assets/bg_home.png'
        if ($k -eq 'p0_16_chase' -or $k -eq 'p0_17_branch') {
            $bg = 'Assets/cg_panic_forest.png'
        }
        elseif ($k -match '^p0_0[6-9]' -or $k -match '^p0_2[0-2]' -or $k -match '^int_02') {
            $bg = 'Assets/bg_school.png'
        }
        elseif ($k -match '^p0_1[5-9]' -or $k -match '^c1_05' -or $k -eq 'end_real_1' -or $k -eq 'end_dawn_1') {
            $bg = 'Assets/bg_forest.png'
        }
        elseif ($k -match '^c1_0[2-4]' -or $k -match '^c1_0[6-7]' -or $k -match '^c3_' -or $k -eq 'end_sleep_2') {
            $bg = 'Assets/bg_archive.png'
        }
        $scene.background = $bg

        if ($k -eq 'p0_01') {
            $scene.music = 'Assets/Audio/bgm_mystery.wav'
        }

        $spk = $scene.characterName
        if ($spk -eq 'Юна') { $scene.characterSprite = 'Assets/char_yuna.png' }
        elseif ($spk -eq 'Хранитель') { $scene.characterSprite = 'Assets/char_keeper.png' }
        elseif ($spk -eq 'Мио') { $scene.characterSprite = 'Assets/char_mio.png' }
        elseif ($spk -eq 'Рен') { $scene.characterSprite = 'Assets/char_ren.png' }
        elseif ($spk -eq 'Хиро') { $scene.characterSprite = 'Assets/char_hiro.png' }
        elseif ($spk -eq 'Мика') { $scene.characterSprite = 'Assets/char_mika.png' }
    }
}

# Разрешаем все ссылки в стабильные ID и имена
foreach ($scene in $scenes) {
    if (-not [string]::IsNullOrWhiteSpace($scene._nextKey)) {
        $nk = $scene._nextKey
        if (-not $idByKey.ContainsKey($nk)) { throw "Missing target key: $nk" }
        $scene.targetSceneId = $idByKey[$nk]
        $scene.targetSceneName = $nameByKey[$nk]
    }
    if ($scene.ContainsKey('_trueKey')) {
        $tk = $scene._trueKey; $fk = $scene._falseKey
        $scene.targetSceneIfTrueId = $idByKey[$tk]; $scene.targetSceneIfTrue = $nameByKey[$tk]
        $scene.targetSceneIfFalseId = $idByKey[$fk]; $scene.targetSceneIfFalse = $nameByKey[$fk]
        $scene.Remove('_trueKey'); $scene.Remove('_falseKey')
    }
    if ($scene.ContainsKey('_choiceOptions')) {
        $resolvedChoices = @()
        foreach ($opt in $scene._choiceOptions) {
            $ok = $opt.targetKey
            if (-not $idByKey.ContainsKey($ok)) { throw "Missing choice target key: $ok" }
            $resolvedChoices += @{
                text = $opt.text
                targetSceneId = $idByKey[$ok]
                targetSceneName = $nameByKey[$ok]
            }
        }
        $scene.choices = $resolvedChoices
        $scene.Remove('_choiceOptions')
    }
    $scene.Remove('_key'); $scene.Remove('_nextKey')
}

$doc = @{
    formatVersion = 1
    mainMenu = @{
        title = 'ОСКОЛКИ ПРОШЛОГО'
        subtitle = 'Каждое воспоминание имеет цену'
        footerText = 'Осколки Прошлого — Версия 0.9.4 (2D Exploration)'
        backgroundColor = '#14161D'
        accentColor = '#CC2A3E'
        titleColor = '#F6F7FA'
    }
    scenes = $scenes
}

$outPath = Join-Path (Split-Path -Parent $PSScriptRoot) 'ShardsOfThePast.novel'
$json = $doc | ConvertTo-Json -Depth 12
[System.IO.File]::WriteAllText($outPath, $json, [System.Text.UTF8Encoding]::new($false))
Write-Host "Generated $outPath with $($scenes.Count) nodes (including 3 2D Exploration puzzles)!"

(() => {
  'use strict';

  const STORAGE_SAVES = 'shards_mobile_saves_v1';
  const STORAGE_ACH = 'shards_mobile_ach_v1';
  const STORAGE_SETTINGS = 'shards_mobile_settings_v1';
  const MAX_SLOTS = 6; // 1..5 manual, 6 = AutoSave

  const isAndroidApk = location.hostname === 'appassets.androidplatform.net';
  const isStandalone = window.matchMedia('(display-mode: standalone)').matches || window.navigator.standalone === true;

  // ==================== DOM ====================
  const $ = (id) => document.getElementById(id);
  const el = {
    stage: $('stage'),
    bgA: $('bgLayerA'),
    bgB: $('bgLayerB'),
    weatherCanvas: $('weatherCanvas'),
    charPrimary: $('charPrimary'),
    charSecondary: $('charSecondary'),
    flashOverlay: $('flashOverlay'),
    loadingScreen: $('loadingScreen'),
    loadingStatus: $('loadingStatus'),
    mainMenuScreen: $('mainMenuScreen'),
    menuBgCanvas: $('menuBgCanvas'),
    menuTitle: $('menuTitle'),
    menuSubtitle: $('menuSubtitle'),
    menuFooter: $('menuFooter'),
    btnContinue: $('btnContinue'),
    btnNewGame: $('btnNewGame'),
    btnMenuLoad: $('btnMenuLoad'),
    btnMenuAch: $('btnMenuAch'),
    btnMenuSettings: $('btnMenuSettings'),
    btnInstallPwa: $('btnInstallPwa'),
    btnBackToSite: $('btnBackToSite'),
    vnHud: $('vnHud'),
    btnHudMenu: $('btnHudMenu'),
    btnHudNotebook: $('btnHudNotebook'),
    notebookBadge: $('notebookBadge'),
    btnHudHistory: $('btnHudHistory'),
    btnHudAuto: $('btnHudAuto'),
    btnHudSave: $('btnHudSave'),
    btnHudLoad: $('btnHudLoad'),
    btnHudSettings: $('btnHudSettings'),
    stageTapZone: $('stageTapZone'),
    choiceOverlay: $('choiceOverlay'),
    choicePrompt: $('choicePrompt'),
    choiceList: $('choiceList'),
    dialogueBox: $('dialogueBox'),
    speakerBadge: $('speakerBadge'),
    dialogueText: $('dialogueText'),
    nextArrow: $('nextArrow'),
    puzzleScreen: $('puzzleScreen'),
    puzzleTitle: $('puzzleTitle'),
    puzzleCounters: $('puzzleCounters'),
    puzzleCanvas: $('puzzleCanvas'),
    puzzlePromptBubble: $('puzzlePromptBubble'),
    puzzleDialogBox: $('puzzleDialogBox'),
    puzzleDialogTitle: $('puzzleDialogTitle'),
    puzzleDialogBody: $('puzzleDialogBody'),
    puzzleDpad: $('puzzleDpad'),
    puzzleHintLine: $('puzzleHintLine'),
    btnPuzzleInteract: $('btnPuzzleInteract'),
    btnPuzzleInteractLabel: $('btnPuzzleInteractLabel'),
    btnPuzzleNotebook: $('btnPuzzleNotebook'),
    btnPuzzleMenu: $('btnPuzzleMenu'),
    toastStack: $('toastStack'),
    notebookModal: $('notebookModal'),
    nbTabs: $('nbTabs'),
    nbContent: $('nbContent'),
    saveLoadModal: $('saveLoadModal'),
    saveLoadTitle: $('saveLoadTitle'),
    saveSlotsList: $('saveSlotsList'),
    historyModal: $('historyModal'),
    historyList: $('historyList'),
    achievementsModal: $('achievementsModal'),
    achievementsList: $('achievementsList'),
    settingsModal: $('settingsModal'),
    inpMusicVol: $('inpMusicVol'),
    inpSfxVol: $('inpSfxVol'),
    inpTextSpeed: $('inpTextSpeed'),
    inpFontSize: $('inpFontSize'),
    valMusicVol: $('valMusicVol'),
    valSfxVol: $('valSfxVol'),
    valTextSpeed: $('valTextSpeed'),
    valFontSize: $('valFontSize'),
    btnClearSaves: $('btnClearSaves'),
    endingModal: $('endingModal'),
    endingTitle: $('endingTitle'),
    endingText: $('endingText'),
    btnEndingMenu: $('btnEndingMenu'),
    btnEndingLoad: $('btnEndingLoad'),
    iosGuideModal: $('iosGuideModal')
  };

  // ==================== STATE ====================
  let novelData = null;
  let sceneById = new Map();
  let sceneByName = new Map();
  let bundledMode = false; // true if ./game.novel is loaded (Android APK)

  let settings = loadJson(STORAGE_SETTINGS, {
    musicVol: 70,
    sfxVol: 85,
    textSpeed: 65,
    fontSize: 17
  });

  let achievements = loadJson(STORAGE_ACH, {}); // id -> { id, title, desc, unlockedAt }
  let saves = loadJson(STORAGE_SAVES, {}); // slot (1..6) -> snapshot

  let state = createFreshGameState();
  let activeBgLayer = 0; // 0 = bgA, 1 = bgB
  let currentBgUrl = '';

  // Typewriter
  let fullText = '';
  let shownChars = 0;
  let typingActive = false;
  let lastFrameTs = 0;
  let autoMode = false;
  let autoWaitTimer = 0;

  // Audio
  let audioUnlocked = false;
  let bgmAudio = new Audio();
  bgmAudio.loop = true;
  bgmAudio.preload = 'auto';
  let currentMusicKey = '';
  let pendingMusicKey = '';

  // PWA install prompt
  let deferredInstallPrompt = null;

  // Notebook active tab
  let activeNbChar = '';
  let saveModalMode = 'load'; // 'save' | 'load'

  function createFreshGameState() {
    return {
      inGame: false,
      currentSceneId: '',
      vars: {},
      notebook: {}, // charName -> [{ text, crossed }]
      unreadNotes: 0,
      history: [],
      background: '',
      weather: 'None',
      music: '',
      windowColor: '#0F1722',
      windowAccentColor: '#CC2A3E'
    };
  }

  function loadJson(key, fallback) {
    try {
      const raw = localStorage.getItem(key);
      return raw ? JSON.parse(raw) : fallback;
    } catch {
      return fallback;
    }
  }

  function saveJson(key, val) {
    try {
      localStorage.setItem(key, JSON.stringify(val));
    } catch {
      // Ignore quota errors
    }
  }

  function resolveAsset(relPath) {
    if (!relPath) return '';
    const norm = relPath.replace(/\\/g, '/').replace(/^\/+/, '');
    const lower = norm.toLowerCase();
    if (lower.startsWith('assets/audio/')) {
      const file = norm.slice('assets/audio/'.length);
      return './audio/' + file;
    }
    if (lower.startsWith('assets/')) {
      const file = norm.slice('assets/'.length);
      return (bundledMode ? './assets/' : '../assets/') + file;
    }
    return norm;
  }

  // ==================== AUDIO ====================
  function unlockAudio() {
    if (audioUnlocked) return;
    audioUnlocked = true;
    applySettings();
    if (pendingMusicKey) {
      playMusic(pendingMusicKey);
      pendingMusicKey = '';
    } else if (currentMusicKey && bgmAudio.paused) {
      bgmAudio.play().catch(() => {});
    }
  }

  function playMusic(assetPath) {
    if (!assetPath) return;
    const url = resolveAsset(assetPath);
    if (currentMusicKey === url && !bgmAudio.paused) return;
    currentMusicKey = url;
    state.music = assetPath;
    if (!audioUnlocked) {
      pendingMusicKey = assetPath;
      return;
    }
    bgmAudio.src = url;
    bgmAudio.volume = Math.max(0, Math.min(1, settings.musicVol / 100));
    bgmAudio.play().catch(() => {
      pendingMusicKey = assetPath;
    });
  }

  function stopMusic() {
    bgmAudio.pause();
    bgmAudio.currentTime = 0;
    currentMusicKey = '';
    pendingMusicKey = '';
    state.music = '';
  }

  function playSfx(assetPath) {
    if (!assetPath || !audioUnlocked) return;
    try {
      const sfx = new Audio(resolveAsset(assetPath));
      sfx.volume = Math.max(0, Math.min(1, settings.sfxVol / 100));
      sfx.play().catch(() => {});
    } catch {
      // ignore
    }
  }

  // ==================== TOASTS ====================
  function showToast(title, body, variant = 'gold') {
    const item = document.createElement('div');
    item.className = 'toast-item' + (variant === 'info' ? ' info' : variant === 'note' ? ' note' : '');
    item.innerHTML = `<div class="toast-title"></div><div class="toast-body"></div>`;
    item.querySelector('.toast-title').textContent = title;
    item.querySelector('.toast-body').textContent = body;
    el.toastStack.appendChild(item);
    setTimeout(() => {
      item.style.opacity = '0';
      item.style.transition = 'opacity 0.3s ease';
      setTimeout(() => item.remove(), 320);
    }, 3400);
  }

  // ==================== BACKGROUND & SPRITES ====================
  function setBackground(assetPath) {
    if (!assetPath) return;
    const url = resolveAsset(assetPath);
    state.background = assetPath;
    if (url === currentBgUrl) return;
    currentBgUrl = url;

    const nextIdx = activeBgLayer === 0 ? 1 : 0;
    const nextEl = nextIdx === 0 ? el.bgA : el.bgB;
    const prevEl = activeBgLayer === 0 ? el.bgA : el.bgB;
    nextEl.style.backgroundImage = `url("${url}")`;
    nextEl.classList.add('active');
    prevEl.classList.remove('active');
    activeBgLayer = nextIdx;
  }

  function guessSpriteSpeakerMatch(spritePath, speakerName) {
    if (!spritePath || !speakerName) return false;
    const sp = spritePath.toLowerCase();
    const nm = speakerName.toLowerCase();
    if (sp.includes('ren') && nm.includes('рен')) return true;
    if (sp.includes('yuna') && nm.includes('юна')) return true;
    if (sp.includes('hiro') && nm.includes('хиро')) return true;
    if (sp.includes('mika') && nm.includes('мика')) return true;
    if (sp.includes('mio') && nm.includes('мио')) return true;
    if (sp.includes('keeper') && (nm.includes('хранитель') || nm.includes('отраж') || nm.includes('голос'))) return true;
    return false;
  }

  function setCharacters(scene) {
    const pUrl = scene.characterSprite ? resolveAsset(scene.characterSprite) : '';
    const sUrl = scene.secondaryCharacterSprite ? resolveAsset(scene.secondaryCharacterSprite) : '';
    const speaker = (scene.characterName || '').trim();

    if (pUrl) {
      if (el.charPrimary.getAttribute('data-src') !== pUrl) {
        el.charPrimary.src = pUrl;
        el.charPrimary.setAttribute('data-src', pUrl);
      }
      el.charPrimary.classList.remove('hidden', 'center', 'left', 'right', 'dimmed', 'anim-bounce');
      el.charPrimary.classList.add(sUrl ? 'left' : 'center');
      if (scene.characterAnimation && scene.characterAnimation !== 'None') {
        void el.charPrimary.offsetWidth;
        el.charPrimary.classList.add('anim-bounce');
      }
    } else {
      el.charPrimary.classList.add('hidden');
    }

    if (sUrl) {
      if (el.charSecondary.getAttribute('data-src') !== sUrl) {
        el.charSecondary.src = sUrl;
        el.charSecondary.setAttribute('data-src', sUrl);
      }
      el.charSecondary.classList.remove('hidden', 'center', 'left', 'right', 'dimmed');
      el.charSecondary.classList.add(pUrl ? 'right' : 'center');
    } else {
      el.charSecondary.classList.add('hidden');
    }

    // Speaker focus dimming when 2 sprites are on screen
    if (pUrl && sUrl && speaker) {
      const pMatch = guessSpriteSpeakerMatch(scene.characterSprite, speaker);
      const sMatch = guessSpriteSpeakerMatch(scene.secondaryCharacterSprite, speaker);
      if (pMatch && !sMatch) {
        el.charSecondary.classList.add('dimmed');
      } else if (sMatch && !pMatch) {
        el.charPrimary.classList.add('dimmed');
      } else {
        el.charSecondary.classList.add('dimmed');
      }
    }
  }

  function applyDialogueColors(scene) {
    if (scene.windowColor) state.windowColor = scene.windowColor;
    if (scene.windowAccentColor) state.windowAccentColor = scene.windowAccentColor;
    const bgHex = state.windowColor || '#0F1722';
    const accHex = state.windowAccentColor || '#CC2A3E';
    document.documentElement.style.setProperty('--dlg-bg', hexToRgba(bgHex, 0.92));
    document.documentElement.style.setProperty('--dlg-accent', accHex);
  }

  function hexToRgba(hex, alpha) {
    const clean = (hex || '').replace('#', '').trim();
    if (clean.length !== 6) return `rgba(13, 17, 29, ${alpha})`;
    const r = parseInt(clean.slice(0, 2), 16);
    const g = parseInt(clean.slice(2, 4), 16);
    const b = parseInt(clean.slice(4, 6), 16);
    if (Number.isNaN(r) || Number.isNaN(g) || Number.isNaN(b)) return `rgba(13, 17, 29, ${alpha})`;
    return `rgba(${r}, ${g}, ${b}, ${alpha})`;
  }

  function triggerShake() {
    el.stage.classList.remove('shaking');
    void el.stage.offsetWidth;
    el.stage.classList.add('shaking');
    setTimeout(() => el.stage.classList.remove('shaking'), 500);
  }

  function triggerFlash(color = '#ffffff') {
    el.flashOverlay.style.background = color;
    el.flashOverlay.classList.add('active');
    setTimeout(() => el.flashOverlay.classList.remove('active'), 110);
  }

  // ==================== WEATHER & MENU PARTICLES ====================
  const weatherParticles = [];
  let activeWeather = 'None';

  function setWeather(mode) {
    if (!mode) return;
    activeWeather = mode;
    state.weather = mode;
    weatherParticles.length = 0;
    const w = el.weatherCanvas.width || window.innerWidth;
    const h = el.weatherCanvas.height || window.innerHeight;

    if (mode === 'Rain') {
      for (let i = 0; i < 90; i++) {
        weatherParticles.push({ x: Math.random() * w, y: Math.random() * h, len: 12 + Math.random() * 14, sp: 460 + Math.random() * 240 });
      }
    } else if (mode === 'Fireflies') {
      for (let i = 0; i < 34; i++) {
        weatherParticles.push({ x: Math.random() * w, y: Math.random() * h, r: 2 + Math.random() * 3, ph: Math.random() * 6.28, vx: (Math.random() - 0.5) * 18, vy: -6 - Math.random() * 14 });
      }
    } else if (mode === 'Shards') {
      for (let i = 0; i < 28; i++) {
        weatherParticles.push({ x: Math.random() * w, y: Math.random() * h, sz: 5 + Math.random() * 9, ang: Math.random() * 6.28, vang: (Math.random() - 0.5) * 1.2, vy: -14 - Math.random() * 20, ph: Math.random() * 6.28 });
      }
    } else if (mode === 'Fog') {
      for (let i = 0; i < 14; i++) {
        weatherParticles.push({ x: Math.random() * w, y: Math.random() * h, r: 90 + Math.random() * 130, vx: 8 + Math.random() * 14, a: 0.05 + Math.random() * 0.07 });
      }
    }
  }

  function fitPuzzleCanvas() {
    if (!el.puzzleCanvas || el.puzzleScreen.classList.contains('hidden')) return;
    const frame = el.puzzleCanvas.parentElement;
    if (!frame) return;
    const availW = frame.clientWidth;
    const availH = frame.clientHeight;
    if (availW <= 0 || availH <= 0) return;

    const ratio = (MAP_W * TILE) / (MAP_H * TILE); // 240 / 160 = 1.5
    let w = availW;
    let h = w / ratio;
    if (h > availH) {
      h = availH;
      w = h * ratio;
    }
    el.puzzleCanvas.style.width = `${Math.max(240, Math.floor(w))}px`;
    el.puzzleCanvas.style.height = `${Math.max(160, Math.floor(h))}px`;
  }

  function resizeWeatherCanvas() {
    el.weatherCanvas.width = window.innerWidth;
    el.weatherCanvas.height = window.innerHeight;
    el.menuBgCanvas.width = window.innerWidth;
    el.menuBgCanvas.height = window.innerHeight;
    if (activeWeather !== 'None') setWeather(activeWeather);
    fitPuzzleCanvas();
  }

  const menuShards = Array.from({ length: 24 }, () => ({
    x: Math.random(),
    y: Math.random(),
    sz: 4 + Math.random() * 10,
    sp: 0.015 + Math.random() * 0.03,
    ang: Math.random() * 6.28
  }));

  function renderWeather(dt, nowSec) {
    const c = el.weatherCanvas;
    const ctx = c.getContext('2d');
    ctx.clearRect(0, 0, c.width, c.height);

    if (activeWeather === 'Rain') {
      ctx.strokeStyle = 'rgba(175, 208, 250, 0.42)';
      ctx.lineWidth = 1.2;
      ctx.beginPath();
      for (const p of weatherParticles) {
        p.y += p.sp * dt;
        p.x -= p.sp * 0.16 * dt;
        if (p.y > c.height) { p.y = -20; p.x = Math.random() * (c.width + 120); }
        ctx.moveTo(p.x, p.y);
        ctx.lineTo(p.x - 3, p.y + p.len);
      }
      ctx.stroke();
    } else if (activeWeather === 'Fireflies') {
      for (const p of weatherParticles) {
        p.x += (p.vx + Math.sin(nowSec + p.ph) * 10) * dt;
        p.y += p.vy * dt;
        if (p.y < -15) p.y = c.height + 15;
        if (p.x < -15) p.x = c.width + 15;
        if (p.x > c.width + 15) p.x = -15;
        const a = 0.35 + 0.65 * (0.5 + 0.5 * Math.sin(nowSec * 2.4 + p.ph));
        const g = ctx.createRadialGradient(p.x, p.y, 0, p.x, p.y, p.r * 3.5);
        g.addColorStop(0, `rgba(215, 245, 255, ${a})`);
        g.addColorStop(1, 'rgba(120, 200, 255, 0)');
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.arc(p.x, p.y, p.r * 3.5, 0, Math.PI * 2);
        ctx.fill();
      }
    } else if (activeWeather === 'Shards') {
      for (const p of weatherParticles) {
        p.y += p.vy * dt;
        p.ang += p.vang * dt;
        if (p.y < -20) { p.y = c.height + 20; p.x = Math.random() * c.width; }
        const a = 0.28 + 0.4 * (0.5 + 0.5 * Math.sin(nowSec * 2 + p.ph));
        ctx.save();
        ctx.translate(p.x, p.y);
        ctx.rotate(p.ang);
        ctx.fillStyle = `rgba(205, 228, 255, ${a})`;
        ctx.beginPath();
        ctx.moveTo(0, -p.sz);
        ctx.lineTo(p.sz * 0.55, 0);
        ctx.lineTo(0, p.sz);
        ctx.lineTo(-p.sz * 0.55, 0);
        ctx.closePath();
        ctx.fill();
        ctx.restore();
      }
    } else if (activeWeather === 'Fog') {
      for (const p of weatherParticles) {
        p.x += p.vx * dt;
        if (p.x - p.r > c.width) p.x = -p.r;
        const g = ctx.createRadialGradient(p.x, p.y, 0, p.x, p.y, p.r);
        g.addColorStop(0, `rgba(185, 200, 225, ${p.a})`);
        g.addColorStop(1, 'rgba(185, 200, 225, 0)');
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.arc(p.x, p.y, p.r, 0, Math.PI * 2);
        ctx.fill();
      }
    }

    // Menu ambient shards
    if (!el.mainMenuScreen.classList.contains('hidden')) {
      const mc = el.menuBgCanvas;
      const mctx = mc.getContext('2d');
      mctx.clearRect(0, 0, mc.width, mc.height);
      for (const s of menuShards) {
        s.y -= s.sp * dt;
        s.ang += 0.5 * dt;
        if (s.y < -0.05) { s.y = 1.05; s.x = Math.random(); }
        mctx.save();
        mctx.translate(s.x * mc.width, s.y * mc.height);
        mctx.rotate(s.ang);
        mctx.fillStyle = 'rgba(242, 85, 106, 0.28)';
        mctx.beginPath();
        mctx.moveTo(0, -s.sz);
        mctx.lineTo(s.sz * 0.6, 0);
        mctx.lineTo(0, s.sz);
        mctx.lineTo(-s.sz * 0.6, 0);
        mctx.closePath();
        mctx.fill();
        mctx.restore();
      }
    }
  }

  // ==================== STORY ENGINE ====================
  function resolveScene(id, name) {
    if (id && sceneById.has(id)) return sceneById.get(id);
    if (name && sceneByName.has(name)) return sceneByName.get(name);
    return null;
  }

  function evaluateCondition(scene) {
    const varName = (scene.conditionVariable || '').trim();
    const op = (scene.conditionOperator || '==').trim();
    const targetRaw = (scene.conditionValue ?? '').toString().trim();
    const curVal = state.vars[varName] ?? 0;

    const numCur = Number(curVal);
    const numTar = Number(targetRaw);
    const bothNum = !Number.isNaN(numCur) && targetRaw !== '' && !Number.isNaN(numTar);

    if (bothNum) {
      switch (op) {
        case '==': return numCur === numTar;
        case '!=': return numCur !== numTar;
        case '>=': return numCur >= numTar;
        case '<=': return numCur <= numTar;
        case '>': return numCur > numTar;
        case '<': return numCur < numTar;
        default: return numCur === numTar;
      }
    }
    const sCur = String(curVal);
    switch (op) {
      case '!=': return sCur !== targetRaw;
      default: return sCur === targetRaw;
    }
  }

  function executeCommandLine(rawLine) {
    const line = rawLine.trim();
    if (!line) return;
    const colon = line.indexOf(':');
    const cmd = (colon >= 0 ? line.slice(0, colon) : line).trim();
    const arg = (colon >= 0 ? line.slice(colon + 1) : '').trim();

    switch (cmd) {
      case 'SetVar': {
        // Formats: "Shards + 1", "ToldFriends = 1", "HP - 1", "X += 2"
        const m = arg.match(/^([A-Za-z0-9_]+)\s*(\+=|-=|=|\+|-|\*|\/)\s*(.+)$/);
        if (m) {
          const [, k, op, valRaw] = m;
          const cur = Number(state.vars[k] ?? 0);
          const numVal = Number(valRaw.trim());
          if (op === '=') {
            state.vars[k] = Number.isNaN(numVal) ? valRaw.trim() : numVal;
          } else if (op === '+' || op === '+=') {
            state.vars[k] = cur + (Number.isNaN(numVal) ? 1 : numVal);
          } else if (op === '-' || op === '-=') {
            state.vars[k] = cur - (Number.isNaN(numVal) ? 1 : numVal);
          } else if (op === '*') {
            state.vars[k] = cur * (Number.isNaN(numVal) ? 1 : numVal);
          } else if (op === '/' && numVal) {
            state.vars[k] = cur / numVal;
          }
        }
        break;
      }
      case 'NoteAdd': {
        const parts = arg.split('|').map((s) => s.trim());
        const who = parts[0] || 'Заметки';
        const fact = parts.slice(1).join(' | ') || arg;
        if (!state.notebook[who]) state.notebook[who] = [];
        if (!state.notebook[who].some((n) => n.text === fact)) {
          state.notebook[who].push({ text: fact, crossed: false });
          state.unreadNotes++;
          updateNotebookBadge();
          showToast('📓 Новая запись в Блокноте', `${who}: ${fact}`, 'note');
        }
        break;
      }
      case 'NoteCross': {
        const parts = arg.split('|').map((s) => s.trim());
        const who = parts[0] || '';
        const needle = (parts.slice(1).join(' | ') || '').toLowerCase();
        const list = state.notebook[who];
        if (list && needle) {
          for (const item of list) {
            if (item.text.toLowerCase().includes(needle)) {
              item.crossed = true;
            }
          }
          state.unreadNotes++;
          updateNotebookBadge();
          showToast('📓 Блокнот обновлён', `${who}: старая версия опровергнута`, 'note');
        }
        break;
      }
      case 'Achievement': {
        const parts = arg.split('|').map((s) => s.trim());
        const id = parts[0] || ('ach_' + Date.now());
        const title = parts[1] || id;
        const desc = parts[2] || '';
        if (!achievements[id]) {
          achievements[id] = { id, title, desc, unlockedAt: new Date().toISOString() };
          saveJson(STORAGE_ACH, achievements);
          showToast(`🏆 Достижение: ${title}`, desc, 'gold');
        }
        break;
      }
      case 'AutoSave': {
        saveToSlot(6, arg || 'Автосохранение');
        showToast('💾 Автосохранение', arg || 'Прогресс сохранён в слот 6', 'info');
        break;
      }
      case 'Shake':
        triggerShake();
        break;
      case 'Flash':
        triggerFlash(arg && arg.startsWith('#') ? arg : '#ffffff');
        break;
      case 'PlaySound':
        playSfx(arg);
        break;
      case 'PlayMusic':
        playMusic(arg);
        break;
      case 'StopMusic':
        stopMusic();
        break;
      case 'Weather':
        setWeather(arg || 'None');
        break;
      case 'Toast': {
        const parts = arg.split('|').map((s) => s.trim());
        showToast(parts[0] || 'Уведомление', parts[1] || '', 'info');
        break;
      }
      default:
        break;
    }
  }

  function enterScene(scene, chainDepth = 0) {
    if (!scene) {
      showEnding('Конец истории', 'Вы добрались до финала текущей ветки. Попробуйте открыть другие концовки!');
      return;
    }
    if (chainDepth > 40) return;

    state.currentSceneId = scene.id;

    if (scene.background) setBackground(scene.background);
    if (scene.music) playMusic(scene.music);
    if (scene.weather) setWeather(scene.weather);
    applyDialogueColors(scene);

    if (scene.nodeType === 'Action') {
      const cmds = (scene.systemCommand || '').split(/\r?\n/);
      for (const line of cmds) executeCommandLine(line);
      const next = resolveScene(scene.targetSceneId, scene.targetSceneName);
      enterScene(next, chainDepth + 1);
      return;
    }

    if (scene.nodeType === 'Condition') {
      const pass = evaluateCondition(scene);
      const next = pass
        ? resolveScene(scene.targetSceneIfTrueId, scene.targetSceneIfTrue)
        : resolveScene(scene.targetSceneIfFalseId, scene.targetSceneIfFalse);
      enterScene(next, chainDepth + 1);
      return;
    }

    if (scene.nodeType === 'Exploration') {
      el.vnHud.classList.add('hidden');
      startPuzzleFromScene(scene);
      return;
    }

    // Dialogue or Choice
    el.puzzleScreen.classList.add('hidden');
    el.vnHud.classList.remove('hidden');
    setCharacters(scene);

    const speaker = (scene.characterName || '').trim();
    if (speaker) {
      el.speakerBadge.textContent = speaker;
      el.speakerBadge.classList.remove('hidden');
    } else {
      el.speakerBadge.classList.add('hidden');
    }

    const bodyText = scene.text || '';
    state.history.push({ speaker: speaker || 'Повествование', text: bodyText });
    if (state.history.length > 80) state.history.shift();

    if (scene.nodeType === 'Choice' && Array.isArray(scene.choices) && scene.choices.length > 0) {
      fullText = bodyText;
      shownChars = fullText.length;
      typingActive = false;
      el.dialogueText.textContent = fullText;
      el.nextArrow.classList.add('hidden');
      renderChoices(scene);
    } else {
      el.choiceOverlay.classList.add('hidden');
      startTypewriter(bodyText);
    }
  }

  function startTypewriter(text) {
    fullText = text || '';
    shownChars = 0;
    typingActive = fullText.length > 0;
    autoWaitTimer = 0;
    el.dialogueText.textContent = '';
    el.nextArrow.classList.toggle('hidden', typingActive);
  }

  function renderChoices(scene) {
    el.choicePrompt.textContent = scene.text || 'Сделайте выбор:';
    el.choiceList.innerHTML = '';
    for (const ch of scene.choices) {
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'choice-btn';
      btn.textContent = ch.text || 'Выбрать';
      btn.addEventListener('click', (ev) => {
        ev.stopPropagation();
        unlockAudio();
        el.choiceOverlay.classList.add('hidden');
        const next = resolveScene(ch.targetSceneId, ch.targetSceneName);
        enterScene(next);
      });
      el.choiceList.appendChild(btn);
    }
    el.choiceOverlay.classList.remove('hidden');
  }

  function advanceDialogue() {
    unlockAudio();
    if (!state.inGame || !el.puzzleScreen.classList.contains('hidden')) return;
    if (!el.choiceOverlay.classList.contains('hidden')) return;
    if (hasOpenModal()) return;

    if (typingActive) {
      shownChars = fullText.length;
      el.dialogueText.textContent = fullText;
      typingActive = false;
      el.nextArrow.classList.remove('hidden');
      return;
    }

    const cur = sceneById.get(state.currentSceneId);
    if (!cur) return;
    const next = resolveScene(cur.targetSceneId, cur.targetSceneName);
    if (!next) {
      showEnding(cur.name || 'Финал', cur.text || 'Вы дошли до концовки!');
      return;
    }
    enterScene(next);
  }

  function showEnding(title, text) {
    autoMode = false;
    el.btnHudAuto.classList.remove('active');
    el.endingTitle.textContent = title;
    el.endingText.textContent = text;
    el.endingModal.classList.remove('hidden');
  }

  // ==================== SAVES / LOAD / NOTEBOOK / MODALS ====================
  function updateNotebookBadge() {
    if (state.unreadNotes > 0) {
      el.notebookBadge.textContent = state.unreadNotes > 9 ? '9+' : String(state.unreadNotes);
      el.notebookBadge.classList.remove('hidden');
    } else {
      el.notebookBadge.classList.add('hidden');
    }
  }

  function openNotebook() {
    state.unreadNotes = 0;
    updateNotebookBadge();
    const chars = Object.keys(state.notebook);
    el.nbTabs.innerHTML = '';
    if (chars.length === 0) {
      el.nbContent.innerHTML = '<div class="empty-state">Блокнот пока пуст. Улики появятся по ходу расследования.</div>';
    } else {
      if (!activeNbChar || !state.notebook[activeNbChar]) activeNbChar = chars[0];
      for (const ch of chars) {
        const b = document.createElement('button');
        b.type = 'button';
        b.className = 'nb-tab' + (ch === activeNbChar ? ' active' : '');
        b.textContent = ch;
        b.addEventListener('click', () => {
          activeNbChar = ch;
          openNotebook();
        });
        el.nbTabs.appendChild(b);
      }
      el.nbContent.innerHTML = '';
      for (const item of state.notebook[activeNbChar]) {
        const div = document.createElement('div');
        div.className = 'nb-fact' + (item.crossed ? ' crossed' : '');
        div.textContent = item.text;
        el.nbContent.appendChild(div);
      }
    }
    el.notebookModal.classList.remove('hidden');
  }

  function saveToSlot(slot, labelOverride = '') {
    const cur = sceneById.get(state.currentSceneId);
    saves[slot] = {
      slot,
      sceneId: state.currentSceneId,
      sceneName: labelOverride || (cur ? cur.name : 'Сцена'),
      savedAt: new Date().toLocaleString('ru-RU'),
      vars: JSON.parse(JSON.stringify(state.vars)),
      notebook: JSON.parse(JSON.stringify(state.notebook)),
      history: state.history.slice(-30),
      background: state.background,
      weather: state.weather,
      music: state.music,
      windowColor: state.windowColor,
      windowAccentColor: state.windowAccentColor
    };
    saveJson(STORAGE_SAVES, saves);
    refreshContinueButton();
  }

  function loadFromSlot(slot) {
    const snap = saves[slot];
    if (!snap) return;
    unlockAudio();
    closeAllModals();
    el.mainMenuScreen.classList.add('hidden');
    state = createFreshGameState();
    state.inGame = true;
    state.vars = JSON.parse(JSON.stringify(snap.vars || {}));
    state.notebook = JSON.parse(JSON.stringify(snap.notebook || {}));
    state.history = Array.isArray(snap.history) ? snap.history.slice() : [];
    state.windowColor = snap.windowColor || '#0F1722';
    state.windowAccentColor = snap.windowAccentColor || '#CC2A3E';
    if (snap.background) setBackground(snap.background);
    if (snap.weather) setWeather(snap.weather);
    if (snap.music) playMusic(snap.music);
    updateNotebookBadge();
    const target = sceneById.get(snap.sceneId) || novelData.scenes[0];
    enterScene(target);
  }

  function openSaveLoadModal(mode) {
    saveModalMode = mode;
    el.saveLoadTitle.textContent = mode === 'save' ? '💾 Сохранить игру' : '📂 Загрузить сохранение';
    el.saveSlotsList.innerHTML = '';
    for (let i = 1; i <= MAX_SLOTS; i++) {
      const snap = saves[i];
      const isAuto = i === 6;
      const btn = document.createElement('button');
      btn.type = 'button';
      btn.className = 'save-slot';
      const title = isAuto ? 'Слот 6 — Автосохранение' : `Слот ${i}`;
      const meta = snap ? `${snap.sceneName} • ${snap.savedAt}` : 'Пустой слот';
      btn.innerHTML = `<div><div class="save-slot-title"></div><div class="save-slot-meta"></div></div><span>${mode === 'save' ? '💾' : '▶'}</span>`;
      btn.querySelector('.save-slot-title').textContent = title;
      btn.querySelector('.save-slot-meta').textContent = meta;
      if (mode === 'load' && !snap) btn.disabled = true;
      btn.addEventListener('click', () => {
        if (mode === 'save') {
          saveToSlot(i);
          showToast('💾 Сохранено', `Прогресс записан в ${title}`, 'info');
          openSaveLoadModal('save');
        } else if (snap) {
          loadFromSlot(i);
        }
      });
      el.saveSlotsList.appendChild(btn);
    }
    el.saveLoadModal.classList.remove('hidden');
  }

  function openHistoryModal() {
    el.historyList.innerHTML = '';
    if (state.history.length === 0) {
      el.historyList.innerHTML = '<div class="empty-state">История пока пуста.</div>';
    } else {
      for (const h of state.history.slice().reverse()) {
        const div = document.createElement('div');
        div.className = 'history-item';
        div.innerHTML = '<div class="history-speaker"></div><div class="history-text"></div>';
        div.querySelector('.history-speaker').textContent = h.speaker;
        div.querySelector('.history-text').textContent = h.text;
        el.historyList.appendChild(div);
      }
    }
    el.historyModal.classList.remove('hidden');
  }

  function openAchievementsModal() {
    const allKnown = [];
    const seen = new Set();
    if (novelData && Array.isArray(novelData.scenes)) {
      for (const s of novelData.scenes) {
        if (s.systemCommand && s.systemCommand.includes('Achievement:')) {
          for (const line of s.systemCommand.split(/\r?\n/)) {
            if (!line.trim().startsWith('Achievement:')) continue;
            const parts = line.split(':').slice(1).join(':').split('|').map((x) => x.trim());
            const id = parts[0];
            if (id && !seen.has(id)) {
              seen.add(id);
              allKnown.push({ id, title: parts[1] || id, desc: parts[2] || '' });
            }
          }
        }
      }
    }
    el.achievementsList.innerHTML = '';
    for (const a of allKnown) {
      const unlocked = Boolean(achievements[a.id]);
      const card = document.createElement('div');
      card.className = 'ach-card' + (unlocked ? '' : ' locked');
      card.innerHTML = '<div class="ach-title"></div><div class="ach-desc"></div>';
      card.querySelector('.ach-title').textContent = (unlocked ? '🏆 ' : '🔒 ') + a.title;
      card.querySelector('.ach-desc').textContent = unlocked ? a.desc : 'Ещё не открыто';
      el.achievementsList.appendChild(card);
    }
    el.achievementsModal.classList.remove('hidden');
  }

  function applySettings() {
    el.inpMusicVol.value = settings.musicVol;
    el.inpSfxVol.value = settings.sfxVol;
    el.inpTextSpeed.value = settings.textSpeed;
    el.inpFontSize.value = settings.fontSize;
    el.valMusicVol.textContent = `${settings.musicVol}%`;
    el.valSfxVol.textContent = `${settings.sfxVol}%`;
    el.valTextSpeed.textContent = String(settings.textSpeed);
    el.valFontSize.textContent = `${settings.fontSize}px`;
    document.documentElement.style.setProperty('--font-size', `${settings.fontSize}px`);
    bgmAudio.volume = Math.max(0, Math.min(1, settings.musicVol / 100));
  }

  function hasOpenModal() {
    return [el.notebookModal, el.saveLoadModal, el.historyModal, el.achievementsModal, el.settingsModal, el.endingModal, el.iosGuideModal]
      .some((m) => !m.classList.contains('hidden'));
  }

  function closeAllModals() {
    [el.notebookModal, el.saveLoadModal, el.historyModal, el.achievementsModal, el.settingsModal, el.endingModal, el.iosGuideModal]
      .forEach((m) => m.classList.add('hidden'));
  }

  function refreshContinueButton() {
    const latestSlot = findLatestSaveSlot();
    el.btnContinue.classList.toggle('hidden', !latestSlot);
  }

  function findLatestSaveSlot() {
    if (saves[6]) return 6;
    for (let i = 1; i <= 5; i++) {
      if (saves[i]) return i;
    }
    return 0;
  }

  function showMainMenu() {
    closeAllModals();
    autoMode = false;
    el.btnHudAuto.classList.remove('active');
    puzzle.active = false;
    el.puzzleScreen.classList.add('hidden');
    el.vnHud.classList.add('hidden');
    el.mainMenuScreen.classList.remove('hidden');
    refreshContinueButton();
  }

  function startNewGame() {
    unlockAudio();
    closeAllModals();
    el.mainMenuScreen.classList.add('hidden');
    state = createFreshGameState();
    state.inGame = true;
    updateNotebookBadge();
    if (novelData && novelData.scenes && novelData.scenes.length > 0) {
      enterScene(novelData.scenes[0]);
    }
  }

  // ==================== 2D PIXEL PUZZLE ENGINE (1:1 WITH Puzzle2D.hpp) ====================
  const TILE = 16;
  const MAP_W = 15;
  const MAP_H = 10;
  const WALK_SPEED = 54;
  const INTERACT_RADIUS = 24;

  const SOLID_TILES = new Set(['WallRoom', 'WindowRain', 'Desk', 'Bed', 'PineTree', 'ShrineStone', 'VoidWall', 'ExitDoor']);

  const puzzle = {
    active: false,
    scene: null,
    preset: '',
    title: '',
    introText: '',
    theme: 0,
    ambient: 'None',
    accent: '#2e9e7a',
    tint: 'rgba(10,14,44,0.14)',
    tiles: [],
    objects: [],
    playerX: 120,
    playerY: 124,
    facing: 0,
    walkTimer: 0,
    moving: false,
    requiredTotal: 0,
    requiredCollected: 0,
    optionalTotal: 0,
    optionalCollected: 0,
    mistakes: 0,
    nextOrderExpected: 1,
    hasExit: false,
    dialogOpen: false,
    readyToFinish: false,
    clock: 0,
    mapOffscreen: null
  };

  const keysHeld = { up: false, down: false, left: false, right: false };

  function hash2d(x, y, seed = 0) {
    let h = ((x * 374761393) ^ (y * 668265263) ^ (seed * 2147483647)) >>> 0;
    h = Math.imul(h ^ (h >>> 13), 1274126177) >>> 0;
    return (h ^ (h >>> 16)) >>> 0;
  }

  function fillTiles(t) {
    puzzle.tiles = new Array(MAP_W * MAP_H).fill(t);
  }
  function setTile(x, y, t) {
    if (x >= 0 && y >= 0 && x < MAP_W && y < MAP_H) puzzle.tiles[y * MAP_W + x] = t;
  }
  function rectTiles(x, y, w, h, t) {
    for (let yy = y; yy < y + h; yy++) for (let xx = x; xx < x + w; xx++) setTile(xx, yy, t);
  }
  function addObj(id, name, inspectText, tileX, tileY, icon, required, orderIndex = 0) {
    puzzle.objects.push({ id, name, inspectText, tileX, tileY, icon, required, orderIndex, collected: false });
  }
  function placePlayer(tx, ty) {
    puzzle.playerX = tx * TILE + 8;
    puzzle.playerY = ty * TILE + 12;
  }

  function buildYunaRoom() {
    puzzle.theme = 0; puzzle.ambient = 'Rain'; puzzle.accent = '#4a90b8'; puzzle.tint = 'rgba(10,14,44,0.14)';
    if (!puzzle.title) puzzle.title = 'Комната Юны';
    puzzle.introText = 'Юна исчезла, а в её комнате остались следы. Осмотри комнату: найди улики и выходи через дверь.';
    fillTiles('FloorWood');
    rectTiles(0, 0, MAP_W, 1, 'WallRoom');
    [3, 7, 11].forEach((x) => setTile(x, 0, 'WindowRain'));
    rectTiles(0, 1, 1, MAP_H, 'WallRoom');
    rectTiles(MAP_W - 1, 1, 1, MAP_H, 'WallRoom');
    rectTiles(0, MAP_H - 1, MAP_W, 1, 'WallRoom');
    setTile(7, MAP_H - 1, 'ExitDoor');
    rectTiles(1, 1, 2, 2, 'Bed');
    rectTiles(10, 1, 2, 1, 'Desk');
    rectTiles(6, 3, 5, 3, 'Rug');

    addObj('desk', 'Стол с рисунками', 'Весь стол завален рисунками: парящие осколки стекла, в которых отражаются знакомые лица, и тёмный лес с ключом. На обороте одного листа: «Он просит не забывать».', 10, 1, 'CluePaper', true);
    addObj('key', 'Латунный ключ-кулон', 'Старый отцовский ключ на цепочке. Металл холодный, как лёд. Юна никогда не снимала его — значит, ключ оставили специально.', 12, 3, 'Key', true);
    addObj('mio_photo', 'Выпавший портрет Мио', 'Лист завалился за кровать: коротковолосая девочка с трещинками на шее. Подпись внизу — «Мио». Кажется, это пропавшая два года назад школьница.', 1, 3, 'Photo', false);
    addObj('door', 'Дверь в коридор', 'Комната осмотрена. Можно выходить.', 7, MAP_H - 1, 'Exit', false);
    placePlayer(7, 7);
  }

  function buildMistyShrine() {
    puzzle.theme = 1; puzzle.ambient = 'Fireflies'; puzzle.accent = '#2e9e7a'; puzzle.tint = 'rgba(4,12,34,0.22)';
    if (!puzzle.title) puzzle.title = 'Туманная чаща — святилище';
    puzzle.introText = 'Светлячки выводят к старому святилищу. Вокруг мерцают три осколка памяти. Собери их все, затем обратись к алтарю.';
    fillTiles('ForestGround');
    rectTiles(0, 0, MAP_W, 1, 'PineTree');
    rectTiles(0, MAP_H - 1, MAP_W, 1, 'PineTree');
    rectTiles(0, 1, 1, MAP_H - 2, 'PineTree');
    rectTiles(MAP_W - 1, 1, 1, MAP_H - 2, 'PineTree');
    [[3, 2], [11, 2], [2, 6], [12, 6], [5, 7], [10, 7], [6, 1], [9, 1]].forEach(([x, y]) => setTile(x, y, 'PineTree'));
    rectTiles(6, 3, 3, 2, 'ShrineStone');

    addObj('shard1', 'Осколок памяти', 'В стекле дрожит летнее море и смех маленькой девочки. Это воспоминание Юны.', 3, 4, 'Shard', true);
    addObj('shard2', 'Осколок памяти', 'В отражении — дождливая дорога и свет фар. Осколок остро режет пальцы.', 11, 4, 'Shard', true);
    addObj('shard3', 'Осколок памяти', 'Тихий голос шепчет: «Не забывай». Осколок тёплый, словно живой.', 7, 7, 'Shard', true);
    addObj('mio_note', 'Старая записка Мио', 'Размокший листок: «Если найдёшь это — не верь зеркалам. Я оставила имя у святилища». Подпись: М.', 2, 1, 'Note', false);
    addObj('altar', 'Алтарь святилища', 'Алтарь вспыхивает, принимая осколки. Туман расступается.', 7, 4, 'Exit', false);
    placePlayer(7, 8);
  }

  function buildGlassLabyrinth() {
    puzzle.theme = 2; puzzle.ambient = 'Shards'; puzzle.accent = '#a855f7'; puzzle.tint = 'rgba(30,10,60,0.12)';
    if (!puzzle.title) puzzle.title = 'Стеклянный Архив — Зал зеркал';
    puzzle.introText = 'Три зеркала хранят воспоминания Юны. Активируй их в правильном порядке — табличка в зале подскажет, в каком.';
    fillTiles('VoidWall');
    rectTiles(1, 1, 13, 8, 'ArchiveFloor');
    setTile(5, 4, 'VoidWall');
    setTile(9, 4, 'VoidWall');
    setTile(7, 0, 'ExitDoor');

    addObj('mirror_rain', 'Зеркало Дождя', 'В зеркале — ночная дорога под ливнем. Пять лет назад. Зеркало вспыхивает холодным светом.', 3, 6, 'Mirror', true, 1);
    addObj('mirror_key', 'Зеркало Ключа', 'В зеркале маленький Рен вкладывает латунный ключ в ладонь сестры: «Если потеряешься — я найду». Зеркало теплеет.', 11, 6, 'Mirror', true, 2);
    addObj('mirror_sea', 'Зеркало Моря', 'В зеркале — тёплый берег и смеющаяся Юна. Последнее воспоминание, которое она берегла. Зеркало вспыхивает золотом.', 7, 2, 'Mirror', true, 3);
    addObj('plaque', 'Табличка Хранителя', '«Архив забирает воспоминания в том порядке, в каком Юна их прятала: сначала боль (Дождь), потом клятву (Ключ), последней — мечту (Море). Чтобы вернуть их — повтори её путь».', 7, 7, 'Note', false);
    addObj('portal', 'Портал Архива', 'Все зеркала горят. Портал открыт — путь к сердцу Архива свободен.', 7, 0, 'Exit', false);
    placePlayer(7, 8);
  }

  function bakePuzzleMap() {
    const off = document.createElement('canvas');
    off.width = MAP_W * TILE;
    off.height = MAP_H * TILE;
    const ctx = off.getContext('2d');

    for (let ty = 0; ty < MAP_H; ty++) {
      for (let tx = 0; tx < MAP_W; tx++) {
        const t = puzzle.tiles[ty * MAP_W + tx];
        const ox = tx * TILE;
        const oy = ty * TILE;
        drawTile(ctx, ox, oy, t, tx, ty);
      }
    }
    puzzle.mapOffscreen = off;
  }

  function drawTile(ctx, ox, oy, t, tx, ty) {
    const rect = (x, y, w, h, c) => { ctx.fillStyle = c; ctx.fillRect(ox + x, oy + y, w, h); };

    if (t === 'FloorWood') {
      rect(0, 0, 16, 16, '#7c563a');
      rect(0, 7, 16, 1, '#583a26');
      rect(0, 15, 16, 1, '#583a26');
      const seam = (ty % 2 === 0) ? 11 : 4;
      rect(seam, 0, 1, 7, '#64442c');
      rect((seam + 7) % 15, 8, 1, 7, '#64442c');
    } else if (t === 'Rug') {
      rect(0, 0, 16, 16, '#742c42');
      rect(2, 2, 12, 12, '#8f3954');
      rect(4, 4, 2, 2, '#d6aa6e');
      rect(10, 10, 2, 2, '#d6aa6e');
      rect(10, 4, 2, 2, '#d6aa6e');
      rect(4, 10, 2, 2, '#d6aa6e');
    } else if (t === 'WallRoom' || t === 'WindowRain') {
      rect(0, 0, 16, 16, '#423c60');
      for (let x = 0; x < 16; x += 4) rect(x, 0, 1, 10, '#3a3456');
      rect(0, 10, 16, 1, '#706698');
      rect(0, 11, 16, 5, '#2c243e');
      if (t === 'WindowRain') {
        rect(3, 1, 10, 9, '#c4b8a0');
        rect(4, 2, 8, 7, '#2a466e');
        rect(7, 2, 2, 7, '#c4b8a0');
        rect(4, 5, 8, 1, '#c4b8a0');
      }
    } else if (t === 'Desk') {
      drawTile(ctx, ox, oy, 'FloorWood', tx, ty);
      rect(1, 3, 14, 11, '#966842');
      rect(1, 3, 14, 1, '#b28258');
      rect(1, 12, 14, 2, '#64442a');
      rect(4, 5, 4, 5, '#ece6d6');
      rect(9, 6, 4, 4, '#e8d8ac');
      rect(11, 5, 1, 1, '#dc3c3c');
    } else if (t === 'Bed') {
      drawTile(ctx, ox, oy, 'FloorWood', tx, ty);
      rect(0, 0, 16, 16, '#566ca8');
      rect(0, 5, 16, 1, '#7088c4');
      rect(0, 10, 16, 1, '#7088c4');
      if (ty === 1) {
        rect(0, 0, 16, 4, '#603c28');
        rect(2, 4, 12, 5, '#eeeaf6');
      }
      if (ty === 2) rect(0, 13, 16, 3, '#603c28');
    } else if (t === 'ForestGround') {
      rect(0, 0, 16, 16, '#1a2c28');
      if (hash2d(tx, ty, 3) % 3 === 0) rect(4, 5, 2, 1, '#26443a');
      if (hash2d(tx, ty, 7) % 2 === 0) rect(10, 11, 2, 1, '#13221f');
    } else if (t === 'PineTree') {
      drawTile(ctx, ox, oy, 'ForestGround', tx, ty);
      rect(6, 11, 4, 5, '#4c3222');
      rect(2, 7, 12, 5, '#153a2e');
      rect(4, 4, 8, 4, '#1d4d3c');
      rect(6, 1, 4, 3, '#27644f');
    } else if (t === 'ShrineStone') {
      drawTile(ctx, ox, oy, 'ForestGround', tx, ty);
      rect(1, 2, 14, 13, '#5c667a');
      rect(2, 3, 12, 2, '#8b96ab');
      rect(4, 7, 8, 4, '#394152');
    } else if (t === 'ArchiveFloor') {
      rect(0, 0, 16, 16, (tx + ty) % 2 === 0 ? '#1b2238' : '#222b46');
      rect(0, 0, 16, 1, '#2e3c62');
      rect(0, 0, 1, 16, '#2e3c62');
    } else if (t === 'VoidWall') {
      rect(0, 0, 16, 16, '#090914');
      if (hash2d(tx, ty, 9) % 5 === 0) rect(6, 6, 1, 1, '#4f46e5');
    } else if (t === 'ExitDoor') {
      rect(0, 0, 16, 16, '#36273f');
      rect(2, 1, 12, 14, '#7c5338');
      rect(4, 3, 8, 10, '#5a3a26');
      rect(10, 8, 2, 2, '#e8b058');
    }
  }

  function startPuzzleFromScene(scene) {
    puzzle.active = true;
    puzzle.scene = scene;
    puzzle.preset = (scene.puzzlePreset || 'yuna_room').trim().toLowerCase();
    puzzle.title = scene.puzzleTitle || '';
    puzzle.objects = [];
    puzzle.requiredTotal = 0;
    puzzle.requiredCollected = 0;
    puzzle.optionalTotal = 0;
    puzzle.optionalCollected = 0;
    puzzle.mistakes = 0;
    puzzle.nextOrderExpected = 1;
    puzzle.hasExit = false;
    puzzle.readyToFinish = false;
    puzzle.clock = 0;
    puzzle.facing = 0;
    keysHeld.up = keysHeld.down = keysHeld.left = keysHeld.right = false;

    if (puzzle.preset === 'misty_shrine') buildMistyShrine();
    else if (puzzle.preset === 'glass_labyrinth') buildGlassLabyrinth();
    else buildYunaRoom();

    for (const o of puzzle.objects) {
      if (o.icon === 'Exit') { puzzle.hasExit = true; continue; }
      if (o.required) puzzle.requiredTotal++;
      else puzzle.optionalTotal++;
    }

    bakePuzzleMap();
    el.puzzleTitle.textContent = puzzle.title;
    updatePuzzleHud();
    openPuzzleDialog(puzzle.title, puzzle.introText);
    el.puzzleScreen.classList.remove('hidden');
    fitPuzzleCanvas();
    requestAnimationFrame(fitPuzzleCanvas);
  }

  function openPuzzleDialog(title, body) {
    puzzle.dialogOpen = true;
    el.puzzleDialogTitle.textContent = title;
    el.puzzleDialogBody.textContent = body;
    el.puzzleDialogBox.classList.remove('hidden');
  }

  function updatePuzzleHud() {
    let txt = `Улики: ${puzzle.requiredCollected} / ${puzzle.requiredTotal}`;
    if (puzzle.optionalTotal > 0) txt += ` • Секреты: ${puzzle.optionalCollected}`;
    if (puzzle.mistakes > 0) txt += ` • Ошибки: ${puzzle.mistakes}`;
    el.puzzleCounters.textContent = txt;
  }

  function isPuzzleBlocked(cx, cy) {
    const xs = [cx - 4, cx + 4];
    const ys = [cy - 4, cy + 1];
    for (const x of xs) {
      for (const y of ys) {
        const tx = Math.floor(x / TILE);
        const ty = Math.floor(y / TILE);
        if (tx < 0 || ty < 0 || tx >= MAP_W || ty >= MAP_H) return true;
        if (SOLID_TILES.has(puzzle.tiles[ty * MAP_W + tx])) return true;
      }
    }
    return false;
  }

  function findNearestPuzzleObject() {
    const fx = [0, 0, -1, 1];
    const fy = [1, -1, 0, 0];
    let best = -1;
    let bestScore = 1e9;
    for (let i = 0; i < puzzle.objects.length; i++) {
      const o = puzzle.objects[i];
      if (o.collected && o.orderIndex === 0 && o.icon !== 'Exit') continue;
      const cx = o.tileX * TILE + 8;
      const cy = o.tileY * TILE + 8;
      const vx = cx - puzzle.playerX;
      const vy = cy - (puzzle.playerY - 4);
      const dist = Math.hypot(vx, vy);
      if (dist > INTERACT_RADIUS) continue;
      const dot = (vx * fx[puzzle.facing] + vy * fy[puzzle.facing]) / Math.max(dist, 1);
      const score = dist - dot * 5;
      if (score < bestScore) { bestScore = score; best = i; }
    }
    return best;
  }

  function handlePuzzleInteract() {
    unlockAudio();
    if (!puzzle.active) return;
    if (puzzle.dialogOpen) {
      puzzle.dialogOpen = false;
      el.puzzleDialogBox.classList.add('hidden');
      if (puzzle.readyToFinish) {
        finishPuzzle();
      }
      return;
    }

    const idx = findNearestPuzzleObject();
    if (idx < 0) return;
    const o = puzzle.objects[idx];

    if (o.icon === 'Exit') {
      if (puzzle.requiredCollected >= puzzle.requiredTotal) {
        openPuzzleDialog(o.name, o.inspectText);
        puzzle.readyToFinish = true;
      } else {
        openPuzzleDialog('Ещё рано', `Нужно сначала найти все ключевые улики (${puzzle.requiredCollected} / ${puzzle.requiredTotal}).`);
      }
      return;
    }

    if (o.orderIndex > 0) {
      if (o.collected) {
        openPuzzleDialog(o.name, 'Это воспоминание уже горит. Остальные зеркала всё ещё ждут.');
        return;
      }
      if (o.orderIndex === puzzle.nextOrderExpected) {
        o.collected = true;
        puzzle.nextOrderExpected++;
        puzzle.requiredCollected++;
        playSfx('Assets/Audio/sfx_glass.wav');
        openPuzzleDialog(o.name, o.inspectText);
      } else {
        let reset = 0;
        for (const other of puzzle.objects) {
          if (other.orderIndex > 0 && other.collected) { other.collected = false; reset++; }
        }
        puzzle.requiredCollected -= reset;
        puzzle.nextOrderExpected = 1;
        puzzle.mistakes++;
        openPuzzleDialog('Зеркало треснуло', `Хронология нарушена! Все зеркала погасли. Попробуй снова. (Ошибок: ${puzzle.mistakes})`);
      }
    } else {
      if (!o.collected) {
        o.collected = true;
        if (o.required) puzzle.requiredCollected++;
        else puzzle.optionalCollected++;
      }
      openPuzzleDialog(o.name, o.inspectText);
    }

    updatePuzzleHud();
    if (!puzzle.hasExit && puzzle.requiredCollected >= puzzle.requiredTotal) {
      puzzle.readyToFinish = true;
    }
  }

  function finishPuzzle() {
    const sc = puzzle.scene;
    puzzle.active = false;
    el.puzzleScreen.classList.add('hidden');
    if (sc && sc.puzzleSecretVar && puzzle.optionalCollected > 0) {
      state.vars[sc.puzzleSecretVar.trim()] = puzzle.optionalCollected;
      showToast('✨ Секрет найден', `Открыта скрытая ветка расследования!`, 'gold');
    }
    const next = sc ? resolveScene(sc.targetSceneId, sc.targetSceneName) : null;
    enterScene(next);
  }

  function updateAndRenderPuzzle(dt) {
    if (!puzzle.active) return;
    puzzle.clock += dt;
    puzzle.moving = false;

    if (!puzzle.dialogOpen && !hasOpenModal()) {
      let dx = 0, dy = 0;
      if (keysHeld.left) dx -= 1;
      if (keysHeld.right) dx += 1;
      if (keysHeld.up) dy -= 1;
      if (keysHeld.down) dy += 1;

      if (dx !== 0 || dy !== 0) {
        if (dy === 0) puzzle.facing = dx < 0 ? 2 : 3;
        else if (dx === 0) puzzle.facing = dy < 0 ? 1 : 0;
        const len = Math.hypot(dx, dy);
        const mx = (dx / len) * WALK_SPEED * dt;
        const my = (dy / len) * WALK_SPEED * dt;
        if (!isPuzzleBlocked(puzzle.playerX + mx, puzzle.playerY)) puzzle.playerX += mx;
        if (!isPuzzleBlocked(puzzle.playerX, puzzle.playerY + my)) puzzle.playerY += my;
        puzzle.moving = true;
        puzzle.walkTimer += dt;
      }
    }

    const near = puzzle.dialogOpen ? -1 : findNearestPuzzleObject();
    if (near >= 0) {
      const o = puzzle.objects[near];
      el.puzzlePromptBubble.textContent = `[E] ${o.name}`;
      el.puzzlePromptBubble.classList.remove('hidden');
      el.btnPuzzleInteractLabel.textContent = o.icon === 'Exit' ? 'Выйти' : 'Осмотреть';
      el.puzzleHintLine.textContent = `Рядом: ${o.name}`;
    } else {
      el.puzzlePromptBubble.classList.add('hidden');
      el.btnPuzzleInteractLabel.textContent = puzzle.dialogOpen ? 'Далее' : 'Осмотреть';
      el.puzzleHintLine.textContent = puzzle.dialogOpen ? 'Нажми «Далее» чтобы закрыть окно' : 'Подойди к светящемуся предмету';
    }

    // Draw 240x160 pixel canvas
    const ctx = el.puzzleCanvas.getContext('2d');
    ctx.imageSmoothingEnabled = false;
    if (puzzle.mapOffscreen) ctx.drawImage(puzzle.mapOffscreen, 0, 0);

    // Rain in windows
    for (let ty = 0; ty < MAP_H; ty++) {
      for (let tx = 0; tx < MAP_W; tx++) {
        if (puzzle.tiles[ty * MAP_W + tx] !== 'WindowRain') continue;
        for (let k = 0; k < 2; k++) {
          const ph = (puzzle.clock * (0.9 + 0.3 * k) + (hash2d(tx, ty, k) % 100) / 100) % 1;
          ctx.fillStyle = 'rgba(150, 190, 235, 0.72)';
          ctx.fillRect(tx * 16 + 5 + k * 5, Math.floor(ty * 16 + 2 + ph * 6), 1, 3);
        }
      }
    }

    // Objects
    const exitReady = puzzle.requiredCollected >= puzzle.requiredTotal;
    for (let i = 0; i < puzzle.objects.length; i++) {
      const o = puzzle.objects[i];
      const isMirror = o.orderIndex > 0;
      if (o.collected && !isMirror && o.icon !== 'Exit') continue;
      const px = o.tileX * 16;
      const py = o.tileY * 16;
      const bob = o.icon === 'Exit' ? 0 : Math.sin(puzzle.clock * 3 + i) * 1.1;
      const pulse = 0.5 + 0.5 * Math.sin(puzzle.clock * 2.5 + i);

      ctx.fillStyle = (o.collected && isMirror)
        ? 'rgba(120, 255, 170, 0.45)'
        : `rgba(242, 180, 90, ${0.18 + 0.25 * pulse})`;
      ctx.beginPath();
      ctx.arc(px + 8, py + 9, 7, 0, Math.PI * 2);
      ctx.fill();

      drawPuzzleIcon(ctx, px, Math.round(py + bob), o.icon, o.icon === 'Exit' && !exitReady, o.collected && isMirror);
    }

    // Hero shadow + pixel sprite
    ctx.fillStyle = 'rgba(0, 0, 0, 0.42)';
    ctx.fillRect(Math.round(puzzle.playerX - 4), Math.round(puzzle.playerY - 1), 8, 3);
    drawHeroPixel(ctx, Math.round(puzzle.playerX - 8), Math.round(puzzle.playerY - 15), puzzle.facing, puzzle.moving ? Math.floor(puzzle.walkTimer * 8) % 2 : 0);

    // Room ambient particles
    if (puzzle.ambient === 'Fireflies') {
      for (let i = 0; i < 14; i++) {
        const x = 14 + (hash2d(i, 3, 11) % 210) + Math.sin(puzzle.clock * 0.7 + i) * 10;
        const y = 12 + (hash2d(i, 7, 13) % 130) + Math.cos(puzzle.clock * 0.5 + i * 1.7) * 8;
        const a = 0.4 + 0.6 * (0.5 + 0.5 * Math.sin(puzzle.clock * 2 + i));
        ctx.fillStyle = `rgba(200, 240, 255, ${a})`;
        ctx.fillRect(Math.round(x), Math.round(y), 2, 2);
      }
    } else if (puzzle.ambient === 'Shards') {
      for (let i = 0; i < 10; i++) {
        const x = 10 + (hash2d(i, 5, 17) % 220) + Math.sin(puzzle.clock * 0.6 + i) * 6;
        const y = ((hash2d(i, 9, 19) % 160) - puzzle.clock * 6 + 3200) % 160;
        ctx.fillStyle = 'rgba(205, 225, 255, 0.6)';
        ctx.fillRect(Math.round(x), Math.round(y), 2, 3);
      }
    }

    if (puzzle.tint) {
      ctx.fillStyle = puzzle.tint;
      ctx.fillRect(0, 0, 240, 160);
    }
  }

  function drawPuzzleIcon(ctx, x, y, icon, locked, lit) {
    const r = (dx, dy, w, h, c) => { ctx.fillStyle = c; ctx.fillRect(x + dx, y + dy, w, h); };
    if (icon === 'CluePaper' || icon === 'Note') {
      r(3, 2, 10, 12, '#f1ebd8');
      r(5, 5, 6, 1, '#64748b');
      r(5, 8, 6, 1, '#64748b');
      r(5, 11, 4, 1, '#cc2a3e');
    } else if (icon === 'Key') {
      r(4, 3, 5, 5, '#eab308');
      r(5, 4, 3, 3, '#1e1b2e');
      r(8, 6, 5, 2, '#eab308');
      r(11, 8, 2, 2, '#eab308');
    } else if (icon === 'Photo') {
      r(2, 2, 12, 12, '#f8fafc');
      r(3, 3, 10, 8, '#6366f1');
      r(6, 5, 4, 4, '#fde68a');
    } else if (icon === 'Shard') {
      r(7, 2, 2, 12, '#93c5fd');
      r(5, 5, 6, 6, '#e0f2fe');
      r(6, 4, 4, 8, '#60a5fa');
    } else if (icon === 'Mirror') {
      r(3, 1, 10, 14, lit ? '#fbbf24' : '#94a3b8');
      r(5, 3, 6, 10, lit ? '#bbf7d0' : '#38bdf8');
      r(6, 4, 2, 4, '#ffffff');
    } else if (icon === 'Exit') {
      r(3, 2, 10, 12, locked ? '#475569' : '#22c55e');
      r(5, 4, 6, 8, locked ? '#1e293b' : '#bbf7d0');
    }
  }

  function drawHeroPixel(ctx, x, y, facing, step) {
    const r = (dx, dy, w, h, c) => { ctx.fillStyle = c; ctx.fillRect(x + dx, y + dy, w, h); };
    // Hair
    r(4, 1, 8, 4, '#1e2235');
    r(3, 3, 10, 3, '#1e2235');
    // Face
    r(4, 5, 8, 4, '#f3d2bc');
    if (facing === 0) {
      r(5, 6, 1, 2, '#111827');
      r(10, 6, 1, 2, '#111827');
    } else if (facing === 2) {
      r(5, 6, 1, 2, '#111827');
    } else if (facing === 3) {
      r(10, 6, 1, 2, '#111827');
    }
    // Jacket (dark school coat + crimson scarf)
    r(4, 9, 8, 4, '#273049');
    r(5, 9, 6, 1, '#cc2a3e');
    // Legs
    const legOff = step === 1 ? 1 : 0;
    r(5, 13, 2, 2 + legOff, '#111827');
    r(9, 13, 2, 3 - legOff, '#111827');
  }

  // ==================== MAIN ANIMATION LOOP ====================
  function loop(ts) {
    const dt = lastFrameTs ? Math.min(0.08, (ts - lastFrameTs) / 1000) : 0.016;
    lastFrameTs = ts;

    if (typingActive) {
      shownChars += settings.textSpeed * dt;
      if (shownChars >= fullText.length) {
        shownChars = fullText.length;
        typingActive = false;
        el.nextArrow.classList.remove('hidden');
      }
      el.dialogueText.textContent = fullText.slice(0, Math.floor(shownChars));
    } else if (autoMode && state.inGame && !puzzle.active && !hasOpenModal() && el.choiceOverlay.classList.contains('hidden')) {
      autoWaitTimer += dt;
      if (autoWaitTimer >= 2.2) {
        autoWaitTimer = 0;
        advanceDialogue();
      }
    }

    renderWeather(dt, ts / 1000);
    updateAndRenderPuzzle(dt);
    requestAnimationFrame(loop);
  }

  // ==================== EVENTS ====================
  function setupEvents() {
    window.addEventListener('pointerdown', unlockAudio, { passive: true });
    window.addEventListener('keydown', unlockAudio);
    window.addEventListener('resize', resizeWeatherCanvas);

    // Main Menu
    el.btnNewGame.addEventListener('click', startNewGame);
    el.btnContinue.addEventListener('click', () => {
      const slot = findLatestSaveSlot();
      if (slot) loadFromSlot(slot);
    });
    el.btnMenuLoad.addEventListener('click', () => openSaveLoadModal('load'));
    el.btnMenuAch.addEventListener('click', openAchievementsModal);
    el.btnMenuSettings.addEventListener('click', () => el.settingsModal.classList.remove('hidden'));
    el.btnInstallPwa.addEventListener('click', async () => {
      if (deferredInstallPrompt) {
        deferredInstallPrompt.prompt();
        await deferredInstallPrompt.userChoice;
        deferredInstallPrompt = null;
      } else {
        el.iosGuideModal.classList.remove('hidden');
      }
    });

    // VN HUD
    el.btnHudMenu.addEventListener('click', showMainMenu);
    el.btnHudNotebook.addEventListener('click', openNotebook);
    el.btnHudHistory.addEventListener('click', openHistoryModal);
    el.btnHudAuto.addEventListener('click', () => {
      autoMode = !autoMode;
      autoWaitTimer = 0;
      el.btnHudAuto.classList.toggle('active', autoMode);
    });
    el.btnHudSave.addEventListener('click', () => openSaveLoadModal('save'));
    el.btnHudLoad.addEventListener('click', () => openSaveLoadModal('load'));
    el.btnHudSettings.addEventListener('click', () => el.settingsModal.classList.remove('hidden'));

    el.stageTapZone.addEventListener('click', advanceDialogue);
    el.dialogueBox.addEventListener('click', advanceDialogue);

    // Puzzle controls (touch + pointer slide)
    const dpadBtns = Array.from(el.puzzleDpad.querySelectorAll('.dpad-btn'));
    const clearDpad = () => {
      keysHeld.up = keysHeld.down = keysHeld.left = keysHeld.right = false;
      dpadBtns.forEach((b) => b.classList.remove('pressed'));
    };
    const activateDir = (dir) => {
      clearDpad();
      if (dir && dir in keysHeld) {
        keysHeld[dir] = true;
        const b = dpadBtns.find((x) => x.dataset.dir === dir);
        if (b) b.classList.add('pressed');
      }
    };

    let dpadPointerId = null;
    const handleDpadPoint = (ev) => {
      const target = document.elementFromPoint(ev.clientX, ev.clientY);
      const btn = target && target.closest ? target.closest('.dpad-btn') : null;
      activateDir(btn ? btn.dataset.dir : '');
    };
    el.puzzleDpad.addEventListener('pointerdown', (ev) => {
      ev.preventDefault();
      dpadPointerId = ev.pointerId;
      el.puzzleDpad.setPointerCapture(ev.pointerId);
      handleDpadPoint(ev);
    });
    el.puzzleDpad.addEventListener('pointermove', (ev) => {
      if (ev.pointerId === dpadPointerId) handleDpadPoint(ev);
    });
    const endDpad = (ev) => {
      if (ev.pointerId === dpadPointerId) {
        dpadPointerId = null;
        clearDpad();
      }
    };
    el.puzzleDpad.addEventListener('pointerup', endDpad);
    el.puzzleDpad.addEventListener('pointercancel', endDpad);

    el.btnPuzzleInteract.addEventListener('click', handlePuzzleInteract);
    el.puzzleDialogBox.addEventListener('click', handlePuzzleInteract);
    el.btnPuzzleNotebook.addEventListener('click', openNotebook);
    el.btnPuzzleMenu.addEventListener('click', showMainMenu);

    // Modals close
    document.querySelectorAll('[data-close]').forEach((node) => {
      node.addEventListener('click', () => {
        const target = $(node.getAttribute('data-close'));
        if (target) target.classList.add('hidden');
      });
    });

    // Settings
    el.inpMusicVol.addEventListener('input', () => {
      settings.musicVol = Number(el.inpMusicVol.value);
      applySettings();
      saveJson(STORAGE_SETTINGS, settings);
    });
    el.inpSfxVol.addEventListener('input', () => {
      settings.sfxVol = Number(el.inpSfxVol.value);
      applySettings();
      saveJson(STORAGE_SETTINGS, settings);
    });
    el.inpTextSpeed.addEventListener('input', () => {
      settings.textSpeed = Number(el.inpTextSpeed.value);
      applySettings();
      saveJson(STORAGE_SETTINGS, settings);
    });
    el.inpFontSize.addEventListener('input', () => {
      settings.fontSize = Number(el.inpFontSize.value);
      applySettings();
      saveJson(STORAGE_SETTINGS, settings);
    });
    el.btnClearSaves.addEventListener('click', () => {
      if (window.confirm('Удалить все сохранения?')) {
        saves = {};
        saveJson(STORAGE_SAVES, saves);
        refreshContinueButton();
        showToast('🗑 Готово', 'Все сохранения очищены', 'info');
      }
    });

    el.btnEndingMenu.addEventListener('click', showMainMenu);
    el.btnEndingLoad.addEventListener('click', () => {
      el.endingModal.classList.add('hidden');
      openSaveLoadModal('load');
    });

    // Keyboard controls
    window.addEventListener('keydown', (ev) => {
      const k = ev.key.toLowerCase();
      if (k === 'escape') {
        if (hasOpenModal()) closeAllModals();
        else if (state.inGame) showMainMenu();
        return;
      }
      if (k === 'n' && state.inGame) {
        if (!el.notebookModal.classList.contains('hidden')) closeAllModals();
        else openNotebook();
        return;
      }
      if (puzzle.active) {
        if (k === 'w' || k === 'arrowup') keysHeld.up = true;
        if (k === 's' || k === 'arrowdown') keysHeld.down = true;
        if (k === 'a' || k === 'arrowleft') keysHeld.left = true;
        if (k === 'd' || k === 'arrowright') keysHeld.right = true;
        if (k === 'e' || k === ' ' || k === 'enter') {
          ev.preventDefault();
          handlePuzzleInteract();
        }
      } else if (state.inGame) {
        if (k === ' ' || k === 'enter') {
          ev.preventDefault();
          advanceDialogue();
        } else if (k === 'l') {
          openHistoryModal();
        }
      }
    });
    window.addEventListener('keyup', (ev) => {
      const k = ev.key.toLowerCase();
      if (k === 'w' || k === 'arrowup') keysHeld.up = false;
      if (k === 's' || k === 'arrowdown') keysHeld.down = false;
      if (k === 'a' || k === 'arrowleft') keysHeld.left = false;
      if (k === 'd' || k === 'arrowright') keysHeld.right = false;
    });

    // PWA install prompt
    window.addEventListener('beforeinstallprompt', (ev) => {
      ev.preventDefault();
      deferredInstallPrompt = ev;
      if (!isAndroidApk && !isStandalone) el.btnInstallPwa.classList.remove('hidden');
    });
  }

  // Android native Back button hook (returns true if consumed)
  window.handleAndroidBack = function handleAndroidBack() {
    if (hasOpenModal()) {
      closeAllModals();
      return true;
    }
    if (state.inGame && el.mainMenuScreen.classList.contains('hidden')) {
      showMainMenu();
      return true;
    }
    return false;
  };

  // ==================== BOOTSTRAP ====================
  async function loadNovel() {
    const candidates = ['./game.novel', '../downloads/ShardsOfThePast.novel'];
    for (const url of candidates) {
      try {
        const res = await fetch(url);
        if (res.ok) {
          bundledMode = (url === './game.novel');
          return await res.json();
        }
      } catch {
        // try next
      }
    }
    throw new Error('Не удалось загрузить файл сценария ShardsOfThePast.novel');
  }

  async function boot() {
    resizeWeatherCanvas();
    applySettings();
    setupEvents();

    if (isAndroidApk) {
      el.btnBackToSite.classList.add('hidden');
      el.btnInstallPwa.classList.add('hidden');
    } else if (!isStandalone) {
      el.btnInstallPwa.classList.remove('hidden');
    }

    // Register Service Worker for offline iPhone/mobile PWA
    if (!isAndroidApk && 'serviceWorker' in navigator && (location.protocol === 'https:' || location.hostname === 'localhost')) {
      navigator.serviceWorker.register('./sw.js').catch(() => {});
    }

    try {
      novelData = await loadNovel();
      sceneById = new Map();
      sceneByName = new Map();
      for (const s of novelData.scenes || []) {
        if (s.id) sceneById.set(s.id, s);
        if (s.name) sceneByName.set(s.name, s);
      }

      if (novelData.mainMenu) {
        if (novelData.mainMenu.title) el.menuTitle.textContent = novelData.mainMenu.title;
        if (novelData.mainMenu.subtitle) el.menuSubtitle.textContent = novelData.mainMenu.subtitle;
        if (novelData.mainMenu.footerText) el.menuFooter.textContent = novelData.mainMenu.footerText + (isAndroidApk ? ' • Android' : ' • Mobile PWA');
      }

      setBackground('Assets/bg_home.png');
      el.loadingScreen.classList.add('hidden');
      showMainMenu();
      requestAnimationFrame(loop);
    } catch (err) {
      el.loadingStatus.textContent = 'Ошибка загрузки: ' + (err && err.message ? err.message : String(err));
    }
  }

  boot();
})();

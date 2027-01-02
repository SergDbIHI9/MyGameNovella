/* ============================================================================
 *  ОСКОЛКИ ПРОШЛОГО & MYGAMENOVELLA v0.9.4 — ИНТЕРАКТИВНЫЙ СКРИПТ САЙТА
 *  1) Живой фон с осколками стекла и светлячками (Canvas)
 *  2) Играбельная 2D пиксельная головоломка «Комната Юны» (WASD + E)
 *  3) Интерактивный Блокнот расследования (NoteAdd / NoteCross)
 *  4) Галерея 6 персонажей, переключатель скриншотов редактора, Lightbox и QA-чеклист
 * ============================================================================ */

(() => {
  "use strict";

  // --------------------------------------------------------------------------
  // 1. ЖИВОЙ ФОН: ОСКОЛКИ СТЕКЛА + СВЕТЛЯЧКИ
  // --------------------------------------------------------------------------
  const bgCanvas = document.getElementById("bgShardsCanvas");
  if (bgCanvas) {
    const ctx = bgCanvas.getContext("2d");
    const particles = [];
    let w = 0;
    let h = 0;

    function resizeBg() {
      w = bgCanvas.width = window.innerWidth;
      h = bgCanvas.height = window.innerHeight;
    }
    window.addEventListener("resize", resizeBg);
    resizeBg();

    for (let i = 0; i < 48; i++) {
      const isShard = i < 20;
      particles.push({
        isShard,
        x: Math.random() * w,
        y: Math.random() * h,
        vx: (Math.random() - 0.5) * (isShard ? 0.25 : 0.45),
        vy: isShard ? -(0.18 + Math.random() * 0.35) : (Math.random() - 0.5) * 0.35,
        size: isShard ? 6 + Math.random() * 14 : 1.5 + Math.random() * 2.5,
        angle: Math.random() * Math.PI * 2,
        rot: (Math.random() - 0.5) * 0.012,
        phase: Math.random() * Math.PI * 2,
        color: isShard
          ? (i % 2 === 0 ? "rgba(204, 42, 62, 0.22)" : "rgba(158, 92, 246, 0.24)")
          : "rgba(232, 176, 88, 0.75)"
      });
    }

    function drawBg(t) {
      ctx.clearRect(0, 0, w, h);
      for (const p of particles) {
        p.x += p.vx;
        p.y += p.vy;
        p.angle += p.rot;
        if (p.x < -30) p.x = w + 30;
        if (p.x > w + 30) p.x = -30;
        if (p.y < -30) p.y = h + 30;
        if (p.y > h + 30) p.y = -30;

        if (p.isShard) {
          ctx.save();
          ctx.translate(p.x, p.y);
          ctx.rotate(p.angle);
          ctx.fillStyle = p.color;
          ctx.strokeStyle = "rgba(255, 255, 255, 0.14)";
          ctx.lineWidth = 1;
          ctx.beginPath();
          ctx.moveTo(0, -p.size);
          ctx.lineTo(p.size * 0.55, 0);
          ctx.lineTo(0, p.size * 0.9);
          ctx.lineTo(-p.size * 0.45, p.size * 0.15);
          ctx.closePath();
          ctx.fill();
          ctx.stroke();
          ctx.restore();
        } else {
          const glow = 0.35 + 0.65 * Math.abs(Math.sin(t * 0.0018 + p.phase));
          ctx.fillStyle = `rgba(232, 176, 88, ${(glow * 0.65).toFixed(2)})`;
          ctx.beginPath();
          ctx.arc(p.x, p.y, p.size, 0, Math.PI * 2);
          ctx.fill();
        }
      }
      requestAnimationFrame(drawBg);
    }
    requestAnimationFrame(drawBg);
  }

  // --------------------------------------------------------------------------
  // 2. ИГРАБЕЛЬНАЯ 2D ПИКСЕЛЬНАЯ ГОЛОВОЛОМКА («КОМНАТА ЮНЫ», 240x160)
  // --------------------------------------------------------------------------
  const pCanvas = document.getElementById("puzzleCanvas");
  if (pCanvas) {
    const pctx = pCanvas.getContext("2d");
    const TILE = 16;
    const MAP_W = 15;
    const MAP_H = 10;

    // # стена, W окно, D стол, B кровать, r ковёр, X выход, . деревянный пол
    const ROOM_ROWS = [
      "####WWW#WWW####",
      "#DD.........BB#",
      "#...........BB#",
      "#...rrrrrrr...#",
      "#...rrrrrrr...#",
      "#...rrrrrrr...#",
      "#.............#",
      "#.............#",
      "#.............#",
      "#######X#######"
    ];

    const dialogEl = document.getElementById("puzzleDialog");
    const dialogTitleEl = document.getElementById("puzzleDialogTitle");
    const dialogBodyEl = document.getElementById("puzzleDialogBody");
    const objectiveEl = document.getElementById("puzzleObjective");
    const secretBadgeEl = document.getElementById("puzzleSecretBadge");
    const resetBtn = document.getElementById("puzzleResetBtn");
    const interactBtn = document.getElementById("puzzleInteractBtn");

    let state = null;
    const keys = { up: false, down: false, left: false, right: false };

    function createInitialState() {
      return {
        x: 7 * TILE + 8,
        y: 8 * TILE + 6,
        facing: 1, // 0 down, 1 up, 2 left, 3 right
        stepTimer: 0,
        dialogOpen: true,
        dialogTitle: "Комната Юны (2D-режим)",
        dialogBody: "Юна исчезла ночью. Осмотри стол с рисунками и найди латунный ключ, чтобы открыть дверь. Подсказка: проверь окно!",
        completed: false,
        secretFound: false,
        objects: [
          {
            id: "drawings", x: 2, y: 2, icon: "note", required: true, secret: false, collected: false,
            title: "Рисунки на столе",
            text: "Сотни набросков парящих осколков зеркала. На обороте подпись Юны: «Он смотрит из стекла»."
          },
          {
            id: "key", x: 11, y: 3, icon: "key", required: true, secret: false, collected: false,
            title: "Латунный ключ-кулон",
            text: "Отцовский кулон Юны. Металл ледяной на ощупь — кажется, замок двери откликается на него."
          },
          {
            id: "mio", x: 5, y: 1, icon: "photo", required: false, secret: true, collected: false,
            title: "Секрет: Портрет Мио!",
            text: "За рамой окна спрятан карандашный портрет девушки с подписью «Мио». Переменная HasMioDrawing = 1!"
          },
          {
            id: "exit", x: 7, y: 9, icon: "exit", required: false, secret: false, collected: false,
            title: "Дверь в коридор",
            text: "Дверь поддалась! В полной игре сцена автоматически переходит к следующему узлу сюжета."
          }
        ]
      };
    }

    function openDialog(title, body) {
      state.dialogOpen = true;
      dialogTitleEl.textContent = title;
      dialogBodyEl.textContent = body;
      dialogEl.classList.remove("hidden");
    }

    function closeDialog() {
      state.dialogOpen = false;
      dialogEl.classList.add("hidden");
    }

    function updateHud() {
      const req = state.objects.filter(o => o.required);
      const got = req.filter(o => o.collected).length;
      if (state.completed) {
        objectiveEl.textContent = "Головоломка пройдена! Выход открыт — переход в сюжет.";
      } else if (got >= req.length) {
        objectiveEl.textContent = `Все улики собраны (${got}/${req.length})! Иди к двери внизу.`;
      } else {
        objectiveEl.textContent = `Обязательные улики: ${got} / ${req.length} • Осмотри комнату`;
      }

      if (state.secretFound) {
        secretBadgeEl.textContent = "★ HasMioDrawing = 1 (Секрет найден!)";
        secretBadgeEl.classList.add("found");
      } else {
        secretBadgeEl.textContent = "Секрет Мио: не найден";
        secretBadgeEl.classList.remove("found");
      }
    }

    function resetPuzzle() {
      state = createInitialState();
      openDialog(state.dialogTitle, state.dialogBody);
      updateHud();
    }

    function isSolidTile(tx, ty) {
      if (tx < 0 || ty < 0 || tx >= MAP_W || ty >= MAP_H) return true;
      const ch = ROOM_ROWS[ty][tx];
      return ch === "#" || ch === "W" || ch === "D" || ch === "B" || ch === "X";
    }

    function isBlocked(cx, cy) {
      const xs = [cx - 4, cx + 4];
      const ys = [cy - 3, cy + 2];
      for (const x of xs) {
        for (const y of ys) {
          if (isSolidTile(Math.floor(x / TILE), Math.floor(y / TILE))) return true;
        }
      }
      return false;
    }

    function findNearestObject() {
      let best = null;
      let bestDist = 26;
      for (const o of state.objects) {
        if (o.collected && o.icon !== "exit") continue;
        const ox = o.x * TILE + 8;
        const oy = o.y * TILE + 8;
        const d = Math.hypot(ox - state.x, oy - (state.y - 3));
        if (d < bestDist) {
          bestDist = d;
          best = o;
        }
      }
      return best;
    }

    function interact() {
      if (state.dialogOpen) {
        closeDialog();
        return;
      }
      const near = findNearestObject();
      if (!near) return;

      if (near.icon === "exit") {
        const reqLeft = state.objects.filter(o => o.required && !o.collected).length;
        if (reqLeft > 0) {
          openDialog("Дверь заперта", `Нужно осмотреть ещё обязательных улик: ${reqLeft}. Поищи на столе и у кровати.`);
        } else {
          state.completed = true;
          updateHud();
          const bonus = state.secretFound
            ? " Ты нашёл секретный портрет Мио — в игре откроется её скрытая сюжетная линия!"
            : " (Кстати, в комнате спрятан секретный портрет Мио у окна — попробуй найти его!)";
          openDialog("✓ 2D-головоломка пройдена!", near.text + bonus);
        }
        return;
      }

      near.collected = true;
      if (near.secret) state.secretFound = true;
      updateHud();
      openDialog(near.title, near.text);
    }

    // Клавиатура (только когда не в фокусе поле ввода)
    window.addEventListener("keydown", (e) => {
      if (e.target && (e.target.tagName === "INPUT" || e.target.tagName === "TEXTAREA")) return;
      const code = e.code;
      const isGameKey = ["KeyW", "KeyA", "KeyS", "KeyD", "ArrowUp", "ArrowDown", "ArrowLeft", "ArrowRight", "KeyE"].includes(code);
      if (!isGameKey) return;

      // Предотвращаем прокрутку страницы стрелками только когда курсор или фокус на головоломке
      if (document.activeElement === pCanvas && code.startsWith("Arrow")) e.preventDefault();
      if (code === "KeyW" || code === "ArrowUp") keys.up = true;
      if (code === "KeyS" || code === "ArrowDown") keys.down = true;
      if (code === "KeyA" || code === "ArrowLeft") keys.left = true;
      if (code === "KeyD" || code === "ArrowRight") keys.right = true;
      if (code === "KeyE") interact();
    });

    window.addEventListener("keyup", (e) => {
      const code = e.code;
      if (code === "KeyW" || code === "ArrowUp") keys.up = false;
      if (code === "KeyS" || code === "ArrowDown") keys.down = false;
      if (code === "KeyA" || code === "ArrowLeft") keys.left = false;
      if (code === "KeyD" || code === "ArrowRight") keys.right = false;
    });

    // Сенсорный D-pad
    document.querySelectorAll(".pad-btn").forEach((btn) => {
      const dir = btn.dataset.dir;
      const press = (v) => (ev) => { ev.preventDefault(); keys[dir] = v; };
      btn.addEventListener("mousedown", press(true));
      btn.addEventListener("mouseup", press(false));
      btn.addEventListener("mouseleave", press(false));
      btn.addEventListener("touchstart", press(true), { passive: false });
      btn.addEventListener("touchend", press(false));
    });

    dialogEl.addEventListener("click", closeDialog);
    interactBtn.addEventListener("click", interact);
    resetBtn.addEventListener("click", resetPuzzle);

    function drawTile(tx, ty, ch, time) {
      const px = tx * TILE;
      const py = ty * TILE;
      // Базовый деревянный пол
      pctx.fillStyle = (tx + ty) % 2 === 0 ? "#4a3326" : "#442e22";
      pctx.fillRect(px, py, TILE, TILE);
      pctx.fillStyle = "#352218";
      pctx.fillRect(px, py + 7, TILE, 1);
      pctx.fillRect(px, py + 15, TILE, 1);

      if (ch === "r") {
        pctx.fillStyle = "#762a42";
        pctx.fillRect(px, py, TILE, TILE);
        pctx.fillStyle = "#9c4662";
        pctx.fillRect(px + 2, py + 2, TILE - 4, TILE - 4);
        pctx.fillStyle = "#d6aa6e";
        pctx.fillRect(px + 6, py + 6, 4, 4);
      } else if (ch === "#") {
        pctx.fillStyle = "#3a3456";
        pctx.fillRect(px, py, TILE, 11);
        pctx.fillStyle = "#2b2440";
        pctx.fillRect(px, py + 11, TILE, 5);
        pctx.fillStyle = "#6c6296";
        pctx.fillRect(px, py + 10, TILE, 1);
      } else if (ch === "W") {
        pctx.fillStyle = "#3a3456";
        pctx.fillRect(px, py, TILE, TILE);
        pctx.fillStyle = "#c4b8a0";
        pctx.fillRect(px + 2, py + 1, 12, 10);
        pctx.fillStyle = "#243c64";
        pctx.fillRect(px + 3, py + 2, 10, 8);
        // Капли дождя за окном
        const dropY = Math.floor((time * 0.015 + tx * 3) % 7);
        pctx.fillStyle = "#8cb4e0";
        pctx.fillRect(px + 5, py + 2 + dropY, 1, 2);
        pctx.fillRect(px + 10, py + 2 + ((dropY + 4) % 7), 1, 2);
        pctx.fillStyle = "#c4b8a0";
        pctx.fillRect(px + 7, py + 2, 2, 8);
        pctx.fillRect(px + 3, py + 5, 10, 1);
      } else if (ch === "D") {
        pctx.fillStyle = "#966842";
        pctx.fillRect(px + 1, py + 2, 14, 11);
        pctx.fillStyle = "#b8845a";
        pctx.fillRect(px + 1, py + 2, 14, 2);
        pctx.fillStyle = "#ece6d6";
        pctx.fillRect(px + 4, py + 5, 5, 5);
      } else if (ch === "B") {
        pctx.fillStyle = "#5c3c28";
        pctx.fillRect(px, py, 16, 16);
        pctx.fillStyle = "#546ca8";
        pctx.fillRect(px + 1, py + 2, 14, 12);
        if (ty === 1) {
          pctx.fillStyle = "#eeeaf6";
          pctx.fillRect(px + 2, py + 2, 12, 5);
        }
      } else if (ch === "X") {
        const unlocked = state.objects.filter(o => o.required && !o.collected).length === 0;
        pctx.fillStyle = unlocked ? "#3a2520" : "#2d1c1e";
        pctx.fillRect(px, py, 16, 16);
        pctx.fillStyle = unlocked ? "#e8b058" : "#80523c";
        pctx.fillRect(px + 2, py + 1, 12, 14);
        pctx.fillStyle = unlocked ? "#fff4c2" : "#cc2a3e";
        pctx.fillRect(px + 10, py + 7, 2, 2);
      }
    }

    function drawObject(o, time) {
      if (o.collected && o.icon !== "exit") return;
      const bob = Math.round(Math.sin(time * 0.005 + o.x) * 1.2);
      const px = o.x * TILE;
      const py = o.y * TILE + bob;

      if (o.icon === "note") {
        pctx.fillStyle = "#f4eed8";
        pctx.fillRect(px + 4, py + 4, 8, 9);
        pctx.fillStyle = "#cc2a3e";
        pctx.fillRect(px + 6, py + 6, 4, 1);
        pctx.fillRect(px + 6, py + 9, 4, 1);
      } else if (o.icon === "key") {
        pctx.fillStyle = "#f2c252";
        pctx.fillRect(px + 4, py + 5, 4, 4);
        pctx.fillRect(px + 8, py + 6, 5, 2);
        pctx.fillRect(px + 11, py + 8, 2, 2);
      } else if (o.icon === "photo") {
        pctx.fillStyle = "#d8b4fe";
        pctx.fillRect(px + 3, py + 4, 10, 9);
        pctx.fillStyle = "#3b2754";
        pctx.fillRect(px + 4, py + 5, 8, 6);
        pctx.fillStyle = "#f9d6c2";
        pctx.fillRect(px + 7, py + 6, 2, 2);
      }
    }

    function drawPlayer() {
      const px = Math.round(state.x - 8);
      const py = Math.round(state.y - 12);
      const step = Math.floor(state.stepTimer * 7) % 2;
      // Тень
      pctx.fillStyle = "rgba(0,0,0,0.45)";
      pctx.fillRect(px + 4, py + 13, 8, 3);
      // Ноги
      pctx.fillStyle = "#1c1f2e";
      pctx.fillRect(px + 5, py + 11 + step, 2, 3);
      pctx.fillRect(px + 9, py + 12 - step, 2, 3);
      // Пальто / школьный пиджак Рена
      pctx.fillStyle = "#262b42";
      pctx.fillRect(px + 4, py + 6, 8, 6);
      pctx.fillStyle = "#cc2a3e";
      pctx.fillRect(px + 7, py + 7, 2, 4);
      // Голова и волосы
      pctx.fillStyle = "#f2cfb8";
      pctx.fillRect(px + 5, py + 2, 6, 5);
      pctx.fillStyle = "#1a1726";
      pctx.fillRect(px + 4, py + 1, 8, 3);
      pctx.fillRect(px + 4, py + 3, 1, 3);
      pctx.fillRect(px + 11, py + 3, 1, 3);
      if (state.facing !== 1) {
        pctx.fillStyle = "#111";
        pctx.fillRect(px + 6, py + 4, 1, 1);
        pctx.fillRect(px + 9, py + 4, 1, 1);
      }
    }

    let lastTime = performance.now();
    function tickPuzzle(now) {
      const dt = Math.min(0.05, (now - lastTime) / 1000);
      lastTime = now;

      if (!state.dialogOpen) {
        let dx = 0;
        let dy = 0;
        if (keys.left) dx -= 1;
        if (keys.right) dx += 1;
        if (keys.up) dy -= 1;
        if (keys.down) dy += 1;
        if (dx !== 0 || dy !== 0) {
          const len = Math.hypot(dx, dy);
          dx = (dx / len) * 62 * dt;
          dy = (dy / len) * 62 * dt;
          if (Math.abs(dx) > Math.abs(dy)) state.facing = dx < 0 ? 2 : 3;
          else state.facing = dy < 0 ? 1 : 0;

          if (!isBlocked(state.x + dx, state.y)) state.x += dx;
          if (!isBlocked(state.x, state.y + dy)) state.y += dy;
          state.stepTimer += dt;
        }
      }

      // Отрисовка карты
      for (let ty = 0; ty < MAP_H; ty++) {
        for (let tx = 0; tx < MAP_W; tx++) {
          drawTile(tx, ty, ROOM_ROWS[ty][tx], now);
        }
      }
      for (const o of state.objects) drawObject(o, now);
      drawPlayer();

      // Подсказка [E] над ближайшим объектом
      const near = findNearestObject();
      if (near && !state.dialogOpen) {
        const bx = Math.max(4, Math.min(200, near.x * TILE - 8));
        const by = Math.max(4, near.y * TILE - 14);
        pctx.fillStyle = "rgba(12, 14, 24, 0.9)";
        pctx.fillRect(bx, by, 36, 11);
        pctx.strokeStyle = "#e8b058";
        pctx.lineWidth = 1;
        pctx.strokeRect(bx + 0.5, by + 0.5, 35, 10);
        pctx.fillStyle = "#ffe09e";
        pctx.font = "bold 7px monospace";
        pctx.fillText("[E] !", bx + 6, by + 8);
      }

      // Лёгкий ночной атмосферный тинт
      pctx.fillStyle = "rgba(14, 18, 42, 0.16)";
      pctx.fillRect(0, 0, 240, 160);

      requestAnimationFrame(tickPuzzle);
    }

    resetPuzzle();
    requestAnimationFrame(tickPuzzle);
  }

  // --------------------------------------------------------------------------
  // 3. ИНТЕРАКТИВНЫЙ БЛОКНОТ РАССЛЕДОВАНИЯ
  // --------------------------------------------------------------------------
  const notebookData = [
    {
      name: "Юна Асаи",
      role: "Младшая сестра Рена • Пропала в ночь у Туманной чащи",
      facts: [
        { text: "Просто убежала из дома после ссоры.", crossed: true },
        { text: "Носила латунный ключ-кулон отца и рисовала осколки зеркала.", crossed: false },
        { text: "В ночь исчезновения окно в её комнате осталось приоткрытым.", crossed: false }
      ],
      hiddenFact: "Скрытая улика: Юна слышала голос из Архива за три дня до исчезновения."
    },
    {
      name: "Мио",
      role: "Пропавшая 2 года назад школьница • Пропускаемый персонаж",
      facts: [
        { text: "Городская легенда, о которой говорят в школе.", crossed: true },
        { text: "Её карандашный портрет спрятан в комнате Юны (HasMioDrawing = 1).", crossed: false }
      ],
      hiddenFact: "Скрытая улика: Мио помнит, как устроен Зал Трёх Зеркал, и может спасти Рена."
    },
    {
      name: "Хранитель Архива",
      role: "Двойник Рена с чёрными глазами • Хозяин Стеклянного Архива",
      facts: [
        { text: "Предлагает честный обмен: осколок правды за одно воспоминание.", crossed: true },
        { text: "Питается чувством вины и паранойей, постепенно стирая друзей из памяти.", crossed: false }
      ],
      hiddenFact: "Скрытая улика: Хранитель не может забрать воспоминание, если Рен не согласен на сделку."
    },
    {
      name: "Рен Асаи",
      role: "Главный герой (18 лет) • Подозреваемый поневоле",
      facts: [
        { text: "Страдает от бессонницы и сонного паралича.", crossed: false },
        { text: "Был найден без сознания у границы северного леса.", crossed: false }
      ],
      hiddenFact: "Скрытая улика: Ключ-кулон реагирует на кровь семьи Асаи."
    }
  ];

  const nbTabsEl = document.getElementById("notebookTabs");
  const nbCharNameEl = document.getElementById("nbCharName");
  const nbCharRoleEl = document.getElementById("nbCharRole");
  const nbFactsListEl = document.getElementById("nbFactsList");
  const nbRevealBtn = document.getElementById("nbRevealBtn");
  let activeNbIndex = 0;

  function renderNotebook() {
    if (!nbTabsEl) return;
    nbTabsEl.innerHTML = "";
    notebookData.forEach((entry, idx) => {
      const btn = document.createElement("button");
      btn.type = "button";
      btn.className = "nb-tab" + (idx === activeNbIndex ? " active" : "");
      btn.textContent = entry.name;
      btn.addEventListener("click", () => {
        activeNbIndex = idx;
        renderNotebook();
      });
      nbTabsEl.appendChild(btn);
    });

    const cur = notebookData[activeNbIndex];
    nbCharNameEl.textContent = cur.name;
    nbCharRoleEl.textContent = cur.role;
    nbRevealBtn.disabled = !cur.hiddenFact;
    nbRevealBtn.textContent = cur.hiddenFact ? "+ Открыть скрытую улику" : "✓ Все улики открыты";

    nbFactsListEl.innerHTML = "";
    cur.facts.forEach((fact) => {
      const li = document.createElement("li");
      li.className = "nb-fact" + (fact.crossed ? " crossed" : "");
      const span = document.createElement("span");
      span.className = "fact-text";
      span.textContent = "• " + fact.text;
      const tag = document.createElement("span");
      tag.className = "fact-tag";
      tag.textContent = fact.crossed ? "ОПРОВЕРГНУТО" : "АКТУАЛЬНО";
      li.appendChild(span);
      li.appendChild(tag);
      li.addEventListener("click", () => {
        fact.crossed = !fact.crossed;
        renderNotebook();
      });
      nbFactsListEl.appendChild(li);
    });
  }

  if (nbRevealBtn) {
    nbRevealBtn.addEventListener("click", () => {
      const cur = notebookData[activeNbIndex];
      if (!cur.hiddenFact) return;
      cur.facts.push({ text: cur.hiddenFact, crossed: false });
      cur.hiddenFact = null;
      renderNotebook();
    });
    renderNotebook();
  }

  // --------------------------------------------------------------------------
  // 4. ГАЛЕРЕЯ 6 ПЕРСОНАЖЕЙ
  // --------------------------------------------------------------------------
  const characters = [
    {
      name: "Рен Асаи",
      sub: "18 лет • Главный герой",
      tag: "Протагонист",
      img: "assets/char_ren.png",
      desc: "Старший брат Юны. После ночи в Туманной чаще попадает под подозрение и вынужден распутать тайну Стеклянного Архива, не потеряв рассудок."
    },
    {
      name: "Юна Асаи",
      sub: "15 лет • Младшая сестра",
      tag: "Ключевая тайна",
      img: "assets/char_yuna.png",
      desc: "Хранила латунный ключ-кулон отца и рисовала осколки зеркала. Её исчезновение запускает цепочку событий во всех четырёх главах."
    },
    {
      name: "Хранитель Архива",
      sub: "Отражение в стекле",
      tag: "Антагонист",
      img: "assets/char_keeper.png",
      desc: "Двойник Рена с чёрными глазами. Даёт правду в обмен на дорогие воспоминания, испытывая героя на каждом шагу."
    },
    {
      name: "Мио",
      sub: "Пропала 2 года назад",
      tag: "Секретный герой",
      img: "assets/char_mio.png",
      desc: "Пропускаемый персонаж: появляется в сюжете только если найти её тайный портрет в 2D-комнате Юны. Ключ к истинной концовке «Рассвет»."
    },
    {
      name: "Хиро",
      sub: "18 лет • Лучший друг",
      tag: "Союзник",
      img: "assets/char_hiro.png",
      desc: "Верный друг Рена с начальной школы. Если Рен пожертвует памятью о нём в Архиве — Хиро перестанет его узнавать в реальности."
    },
    {
      name: "Мика",
      sub: "18 лет • Одноклассница",
      tag: "Исследователь",
      img: "assets/char_mika.png",
      desc: "Наблюдательная подруга, помогающая проверять старые газеты и дела о пропавших в префектуре."
    }
  ];

  const charGrid = document.getElementById("charactersGrid");
  if (charGrid) {
    characters.forEach((c) => {
      const card = document.createElement("article");
      card.className = "card char-card";
      card.innerHTML = `
        <div class="char-portrait">
          <img src="${c.img}" alt="${c.name}" loading="lazy" />
          <span class="char-tag">${c.tag}</span>
        </div>
        <div class="char-body">
          <h3>${c.name}</h3>
          <div class="char-sub">${c.sub}</div>
          <p>${c.desc}</p>
        </div>
      `;
      charGrid.appendChild(card);
    });
  }

  // --------------------------------------------------------------------------
  // 5. ПЕРЕКЛЮЧАТЕЛЬ СКРИНШОТОВ РЕДАКТОРА
  // --------------------------------------------------------------------------
  const screenImg = document.getElementById("engineScreenImg");
  const screenCaption = document.getElementById("engineScreenCaption");
  document.querySelectorAll(".screen-tab").forEach((tab) => {
    tab.addEventListener("click", () => {
      document.querySelectorAll(".screen-tab").forEach((t) => t.classList.remove("active"));
      tab.classList.add("active");
      screenImg.src = tab.dataset.img;
      screenCaption.textContent = tab.dataset.caption;
    });
  });

  // --------------------------------------------------------------------------
  // 6. ГАЛЕРЕЯ ОБОЕВ И АРТОВ + LIGHTBOX
  // --------------------------------------------------------------------------
  const galleryItems = [
    { src: "assets/hero_banner.jpg", title: "Промо-баннер v0.9.4 — Рен и Юна у зеркал" },
    { src: "assets/pixel_puzzle_art.jpg", title: "Пиксель-арт 2D-головоломки — Комната Юны" },
    { src: "assets/wallpaper_01_shards_mirror.png", title: "Обои 01 — Осколки зеркала" },
    { src: "assets/wallpaper_02_yuna_fireflies.png", title: "Обои 02 — Юна и светлячки" },
    { src: "assets/wallpaper_03_mio_shrine.png", title: "Обои 03 — Мио у лесного святилища" },
    { src: "assets/wallpaper_04_glass_archive.png", title: "Обои 04 — Стеклянный Архив" },
    { src: "assets/wallpaper_05_school_dusk.png", title: "Обои 05 — Школьный двор на закате" },
    { src: "assets/wallpaper_06_dawn_ending.png", title: "Обои 06 — Истинная концовка «Рассвет»" }
  ];

  const galleryGrid = document.getElementById("galleryGrid");
  const lightboxModal = document.getElementById("lightboxModal");
  const lightboxImg = document.getElementById("lightboxImg");
  const lightboxTitle = document.getElementById("lightboxTitle");
  const lightboxDownload = document.getElementById("lightboxDownload");

  if (galleryGrid) {
    galleryItems.forEach((item) => {
      const el = document.createElement("div");
      el.className = "gallery-item";
      el.innerHTML = `<img src="${item.src}" alt="${item.title}" loading="lazy" /><span>${item.title}</span>`;
      el.addEventListener("click", () => {
        lightboxImg.src = item.src;
        lightboxImg.alt = item.title;
        lightboxTitle.textContent = item.title;
        lightboxDownload.href = item.src;
        lightboxModal.classList.remove("hidden");
      });
      galleryGrid.appendChild(el);
    });
  }

  // --------------------------------------------------------------------------
  // 7. МОДАЛЬНОЕ ОКНО QA-ЧЕКЛИСТА (С СОХРАНЕНИЕМ В LOCALSTORAGE)
  // --------------------------------------------------------------------------
  const qaItems = [
    "Запуск Play_ShardsOfThePast.bat без ошибок EngineCore.dll и шрифтов",
    "Главное меню: кастомные цвета, настройки громкости, скорости печати и полного экрана",
    "2D-головоломка «Комната Юны»: WASD-движение, коллизии, поиск секрета Мио (HasMioDrawing = 1)",
    "2D-головоломка «Заброшенное святилище»: Блокнот (N) и Меню (Esc) возвращают обратно в 2D",
    "2D-головоломка «Зал Трёх Зеркал»: сброс при неверном порядке и открытие выхода при 1 → 2 → 3",
    "Два персонажа в кадре с мягким затемнением + смена погоды (Rain/Fog/Fireflies/Shards)",
    "Блокнот расследования (N): добавление улик, красное зачёркивание и сохранение в слотах",
    "Автосохранение (AutoSave), ручные слоты 1–6 (F5/F9) и глобальные Достижения",
    "Все 4 концовки + секретная встреча с Мио достижимы без тупиков",
    "Редактор: узел 2D-головоломки, Конструктор команд, Undo/Redo и вкладка Variables (Live)"
  ];

  const qaModal = document.getElementById("qaModal");
  const qaListEl = document.getElementById("qaChecklistItems");
  const qaProgressEl = document.getElementById("qaProgressText");
  const qaResetBtn = document.getElementById("qaResetBtn");
  const QA_KEY = "mgn_qa_v094_checks";

  function loadQaState() {
    try {
      return JSON.parse(localStorage.getItem(QA_KEY) || "[]");
    } catch {
      return [];
    }
  }

  function renderQa() {
    const checked = new Set(loadQaState());
    qaListEl.innerHTML = "";
    qaItems.forEach((text, idx) => {
      const label = document.createElement("label");
      label.className = "qa-item" + (checked.has(idx) ? " done" : "");
      const cb = document.createElement("input");
      cb.type = "checkbox";
      cb.checked = checked.has(idx);
      cb.addEventListener("change", () => {
        if (cb.checked) checked.add(idx);
        else checked.delete(idx);
        localStorage.setItem(QA_KEY, JSON.stringify([...checked]));
        renderQa();
      });
      const span = document.createElement("span");
      span.textContent = text;
      label.appendChild(cb);
      label.appendChild(span);
      qaListEl.appendChild(label);
    });
    qaProgressEl.textContent = `Проверено: ${checked.size} / ${qaItems.length}`;
  }

  const openQa = () => {
    renderQa();
    qaModal.classList.remove("hidden");
  };
  document.getElementById("openQaModalBtn")?.addEventListener("click", openQa);
  document.getElementById("openQaModalBtn2")?.addEventListener("click", openQa);
  qaResetBtn?.addEventListener("click", () => {
    localStorage.removeItem(QA_KEY);
    renderQa();
  });

  // --------------------------------------------------------------------------
  // 8. СВОРАЧИВАЕМОЕ МОБИЛЬНОЕ МЕНЮ (СТРЕЛКА) И КНОПКА «НАВЕРХ»
  // --------------------------------------------------------------------------
  const navbarEl = document.getElementById("siteNavbar");
  const navToggleBtn = document.getElementById("navToggleBtn");
  const navLinksEl = document.getElementById("navLinks");

  function setMobileMenuOpen(open) {
    if (!navbarEl || !navToggleBtn) return;
    navbarEl.classList.toggle("menu-open", open);
    navToggleBtn.setAttribute("aria-expanded", open ? "true" : "false");
  }

  navToggleBtn?.addEventListener("click", (e) => {
    e.stopPropagation();
    const isOpen = navbarEl?.classList.contains("menu-open");
    setMobileMenuOpen(!isOpen);
  });

  navLinksEl?.querySelectorAll("a").forEach((link) => {
    link.addEventListener("click", () => setMobileMenuOpen(false));
  });

  document.addEventListener("click", (e) => {
    if (navbarEl?.classList.contains("menu-open") && !navbarEl.contains(e.target)) {
      setMobileMenuOpen(false);
    }
  });

  const scrollTopBtn = document.getElementById("scrollTopBtn");
  if (scrollTopBtn) {
    window.addEventListener("scroll", () => {
      scrollTopBtn.classList.toggle("hidden", window.scrollY < 420);
    }, { passive: true });
    scrollTopBtn.addEventListener("click", () => {
      window.scrollTo({ top: 0, behavior: "smooth" });
    });
  }

  // Закрытие всех модальных окон и мобильного меню
  document.querySelectorAll("[data-close]").forEach((el) => {
    el.addEventListener("click", () => {
      document.getElementById(el.dataset.close)?.classList.add("hidden");
    });
  });
  window.addEventListener("keydown", (e) => {
    if (e.key === "Escape") {
      lightboxModal?.classList.add("hidden");
      qaModal?.classList.add("hidden");
      setMobileMenuOpen(false);
    }
  });
})();

"""
Очистка и довырезка спрайтов персонажей (Assets/char_*.png) v2:
  1. Сохраняет оригиналы в scratch/char_orig/.
  2. У Хранителя (char_keeper.png) удаляет белые «карманы» в дымке вокруг рук/низа,
     НЕ трогая лицо и шею (защищена зона x=[165..240], y<225).
  3. У Мио (char_mio.png) переводит белые внешние облачка тумана в мягкую полупрозрачную дымку.
  4. У всех персонажей удаляет мелкие замкнутые чисто-белые «дырки» фона между волосами/руками
     (только чистый белый лист lum > 246, sat < 8, без касания глаз, лица и белых рубашек/свитера).
  5. Проводит matte decontamination (color bleeding) по всему контуру для устранения белого ореола.
"""
import glob
import os
import shutil
from collections import deque
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ASSETS_DIR = r"d:\MyGameNovella\Assets"
SCRATCH_DIR = r"C:\Users\BloodShot\.gemini\antigravity\brain\5189abb5-1db9-4074-a688-cc6b33de4804\scratch"
BACKUP_DIR = os.path.join(SCRATCH_DIR, "char_orig")
OUT_PREVIEW_DIR = os.path.join(SCRATCH_DIR, "char_cleaned")
COMPARE_PATH = os.path.join(SCRATCH_DIR, "char_compare.png")

os.makedirs(BACKUP_DIR, exist_ok=True)
os.makedirs(OUT_PREVIEW_DIR, exist_ok=True)


def dilate_mask(mask: np.ndarray, iters: int = 1) -> np.ndarray:
    m = mask.copy()
    for _ in range(iters):
        p = np.pad(m, 1, mode="constant", constant_values=False)
        m = (
            p[:-2, :-2] | p[:-2, 1:-1] | p[:-2, 2:]
            | p[1:-1, :-2] | p[1:-1, 1:-1] | p[1:-1, 2:]
            | p[2:, :-2] | p[2:, 1:-1] | p[2:, 2:]
        )
    return m


def remove_keeper_white_pockets(arr: np.ndarray) -> np.ndarray:
    """Убирает белые участки фона внутри чёрного дыма Хранителя, бережно сохраняя лицо и шею."""
    h, w, _ = arr.shape
    out = arr.astype(np.float32).copy()
    r, g, b, a = out[:, :, 0], out[:, :, 1], out[:, :, 2], out[:, :, 3]
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    sat = np.maximum(np.maximum(r, g), b) - np.minimum(np.minimum(r, g), b)

    yy, xx = np.ogrid[:h, :w]
    # Защищаем лицо и шею Хранителя (центр вверху до воротника y < 225)
    protected_face_neck = (yy < 225) & (xx >= 155) & (xx <= 250)
    eligible = (yy > 180) & (~protected_face_neck)

    bright_bg = eligible & (a > 0) & (lum > 226) & (sat < 18)
    smoke_zone = eligible & (a > 0) & (lum > 150) & (sat < 22)
    seed = bright_bg | (dilate_mask(a == 0, 2) & smoke_zone)

    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    ys, xs = np.where(seed)
    for y0, x0 in zip(ys, xs):
        visited[y0, x0] = True
        q.append((y0, x0))
    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx] and smoke_zone[ny, nx]:
                visited[ny, nx] = True
                q.append((ny, nx))

    smoke_alpha = np.clip((242.0 - lum) / (242.0 - 110.0), 0.0, 1.0) * (a / 255.0) * 255.0
    out[:, :, 3] = np.where(visited, smoke_alpha, a)
    out[:, :, 0] = np.where(visited, 28.0, r)
    out[:, :, 1] = np.where(visited, 30.0, g)
    out[:, :, 2] = np.where(visited, 38.0, b)
    return np.clip(out, 0, 255).astype(np.uint8)


def remove_mio_white_mist_halo(arr: np.ndarray) -> np.ndarray:
    """Переводит белёсые облачка дымки вокруг плеч и юбки Мио в мягкую полупрозрачность."""
    h, w, _ = arr.shape
    out = arr.astype(np.float32).copy()
    r, g, b, a = out[:, :, 0], out[:, :, 1], out[:, :, 2], out[:, :, 3]
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    sat = np.maximum(np.maximum(r, g), b) - np.minimum(np.minimum(r, g), b)

    yy, xx = np.ogrid[:h, :w]
    # Внешняя полоса вокруг уже вырезанного силуэта (до 16px), но не трогаем лицо/руки в центре
    near_transp = dilate_mask(a == 0, 16)
    # Белые облака тумана находятся снаружи тела (lum > 208, sat < 24, y > 185)
    # Защищаем светлые руки/шею Мио (они имеют чёткий тёмный контур, а туман — размытый без контура;
    # поэтому используем flood-fill ТОЛЬКО от самого внешнего края a==0 внутрь светлых пикселей!)
    mist_candidate = (yy > 185) & near_transp & (a > 0) & (lum > 232) & (sat < 14)
    seed = dilate_mask(a == 0, 2) & mist_candidate
    visited = np.zeros((h, w), dtype=bool)
    q = deque()
    ys, xs = np.where(seed)
    for y0, x0 in zip(ys, xs):
        visited[y0, x0] = True
        q.append((y0, x0))
    while q:
        cy, cx = q.popleft()
        for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
            if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx] and mist_candidate[ny, nx]:
                visited[ny, nx] = True
                q.append((ny, nx))

    new_alpha = np.clip((236.0 - lum) / 65.0, 0.0, 1.0) * (a / 255.0) * 145.0
    out[:, :, 3] = np.where(visited, new_alpha, a)
    out[:, :, 0] = np.where(visited, 128.0, r)
    out[:, :, 1] = np.where(visited, 146.0, g)
    out[:, :, 2] = np.where(visited, 162.0, b)
    return np.clip(out, 0, 255).astype(np.uint8)


def remove_small_white_hair_arm_holes(arr: np.ndarray, name: str) -> np.ndarray:
    """
    Находит и вырезает мелкие замкнутые чисто-белые просветы фона (между прядями волос или руками/туловищем),
    не затрагивая глаза (y<195 в центральной зоне лица) и белые воротники/рубашки.
    """
    if name in ("char_yuna.png", "char_keeper.png", "char_mio.png"):
        return arr

    h, w, _ = arr.shape
    out = arr.copy()
    r, g, b, a = out[:, :, 0].astype(int), out[:, :, 1].astype(int), out[:, :, 2].astype(int), out[:, :, 3]
    pure_white = (a > 200) & (r >= 246) & (g >= 246) & (b >= 246)

    # Защищённая зона лица и центра груди (глаза, зубы, белые рубашки и воротники)
    yy, xx = np.ogrid[:h, :w]
    protected = ((yy >= 95) & (yy <= 200) & (xx >= 150) & (xx <= 255))  # лицо + глаза
    if name in ("char_mika.png", "char_hiro.png"):
        # Белая рубашка/воротник в центре груди
        protected = protected | ((yy >= 195) & (yy <= 345) & (xx >= 155) & (xx <= 245))

    cand = pure_white & (~protected)
    visited = np.zeros((h, w), dtype=bool)
    for y0 in range(h):
        for x0 in range(w):
            if not cand[y0, x0] or visited[y0, x0]:
                continue
            comp = []
            q = deque([(y0, x0)])
            visited[y0, x0] = True
            while q:
                cy, cx = q.popleft()
                comp.append((cy, cx))
                for ny, nx in ((cy - 1, cx), (cy + 1, cx), (cy, cx - 1), (cy, cx + 1)):
                    if 0 <= ny < h and 0 <= nx < w and not visited[ny, nx] and cand[ny, nx]:
                        visited[ny, nx] = True
                        q.append((ny, nx))
            # Удаляем чисто-белые замкнутые просветы размером от 15 до 1800 px (фон между волосами/руками)
            if 15 <= len(comp) <= 1800:
                ys_c = [p[0] for p in comp]
                xs_c = [p[1] for p in comp]
                out[ys_c, xs_c, 3] = 0
                # Также немного подчистим 1px светлую кайму вокруг этой дырки
                hole_mask = np.zeros((h, w), dtype=bool)
                hole_mask[ys_c, xs_c] = True
                rim = dilate_mask(hole_mask, 1) & (~hole_mask) & (out[:, :, 3] > 0)
                lum_r = 0.299 * out[:, :, 0] + 0.587 * out[:, :, 1] + 0.114 * out[:, :, 2]
                out[:, :, 3] = np.where(rim & (lum_r > 215), 0, out[:, :, 3])
    return out


def defringe_sprite(arr: np.ndarray) -> np.ndarray:
    """Универсальная очистка белой каймы (defringe + color bleeding + мягкое сглаживание контура)."""
    out = arr.astype(np.float32).copy()
    r, g, b, a = out[:, :, 0], out[:, :, 1], out[:, :, 2], out[:, :, 3]
    lum = 0.299 * r + 0.587 * g + 0.114 * b
    sat = np.maximum(np.maximum(r, g), b) - np.minimum(np.minimum(r, g), b)

    # 1. Срезаем 1px белой «корочки» прямо на границе с прозрачностью
    for _ in range(2):
        transp = out[:, :, 3] < 16
        outer1 = (~transp) & dilate_mask(transp, 1)
        white_crust = outer1 & (lum > 224) & (sat < 20) & (out[:, :, 3] < 248)
        out[:, :, 3] = np.where(white_crust, 0.0, out[:, :, 3])
        hard_crust = outer1 & (lum > 238) & (sat < 14)
        out[:, :, 3] = np.where(hard_crust, 0.0, out[:, :, 3])

    # 2. Color bleeding из чистой сердцевины наружу
    a_now = out[:, :, 3]
    transp_now = a_now < 8
    near_edge = dilate_mask(transp_now, 2)
    bright_edge = near_edge & (lum > 185) & (sat < 30)
    solid_core = (a_now >= 245) & (~bright_edge) & (~dilate_mask(transp_now, 1))

    rgb = out[:, :, :3].copy()
    valid = solid_core.copy()

    for _ in range(4):
        need = (~valid) & (a_now > 0)
        if not np.any(need):
            break
        v_f = valid.astype(np.float32)
        p_rgb = np.pad(rgb * v_f[:, :, None], ((1, 1), (1, 1), (0, 0)), mode="constant")
        p_cnt = np.pad(v_f, ((1, 1), (1, 1)), mode="constant")
        sum_rgb = (
            p_rgb[:-2, :-2] + p_rgb[:-2, 1:-1] + p_rgb[:-2, 2:]
            + p_rgb[1:-1, :-2] + p_rgb[1:-1, 2:]
            + p_rgb[2:, :-2] + p_rgb[2:, 1:-1] + p_rgb[2:, 2:]
        )
        cnt = (
            p_cnt[:-2, :-2] + p_cnt[:-2, 1:-1] + p_cnt[:-2, 2:]
            + p_cnt[1:-1, :-2] + p_cnt[1:-1, 2:]
            + p_cnt[2:, :-2] + p_cnt[2:, 1:-1] + p_cnt[2:, 2:]
        )
        can_fill = need & (cnt > 0)
        avg_rgb = sum_rgb / np.maximum(cnt[:, :, None], 1.0)
        replace_mask = can_fill & ((a_now < 245) | ((lum > 185) & (sat < 30)))
        rgb = np.where(replace_mask[:, :, None], avg_rgb, rgb)
        valid = valid | can_fill

    out[:, :, :3] = rgb

    # 3. Мягкий антиалиасинг внешней 1px кромки
    alpha_img = Image.fromarray(np.clip(out[:, :, 3], 0, 255).astype(np.uint8), mode="L")
    smooth_alpha = np.array(alpha_img.filter(ImageFilter.GaussianBlur(radius=0.55)), dtype=np.float32)
    outer_band = dilate_mask(out[:, :, 3] < 8, 1) & (out[:, :, 3] > 0)
    out[:, :, 3] = np.where(outer_band, np.minimum(out[:, :, 3], smooth_alpha), out[:, :, 3])
    out[:, :, 3] = np.where(out[:, :, 3] < 6, 0.0, out[:, :, 3])

    return np.clip(out, 0, 255).astype(np.uint8)


def process_all():
    paths = sorted(glob.glob(os.path.join(ASSETS_DIR, "char_*.png")))
    tiles = []

    for p in paths:
        name = os.path.basename(p)
        backup_path = os.path.join(BACKUP_DIR, name)
        if not os.path.exists(backup_path):
            shutil.copy2(p, backup_path)

        orig_im = Image.open(backup_path).convert("RGBA")
        arr = np.array(orig_im)

        cleaned = arr.copy()
        if name == "char_keeper.png":
            cleaned = remove_keeper_white_pockets(cleaned)
        elif name == "char_mio.png":
            cleaned = remove_mio_white_mist_halo(cleaned)
        cleaned = remove_small_white_hair_arm_holes(cleaned, name)
        cleaned = defringe_sprite(cleaned)

        cleaned_im = Image.fromarray(cleaned, mode="RGBA")
        cleaned_im.save(os.path.join(OUT_PREVIEW_DIR, name), optimize=True)

        alpha = cleaned[:, :, 3]
        edge = (alpha > 10) & dilate_mask(alpha == 0, 1)
        bright_edge = edge & (cleaned[:, :, 0] > 210) & (cleaned[:, :, 1] > 210) & (cleaned[:, :, 2] > 210)
        print(f"{name:18s} cleaned bright_edge={bright_edge.sum():4d} (total edge={edge.sum():4d})")

        tiles.append((name, orig_im, cleaned_im))

    cell_w, cell_h = 260, 350
    sheet = Image.new("RGB", (cell_w * len(tiles), cell_h * 2 + 40), (14, 17, 24))
    draw = ImageDraw.Draw(sheet)
    for idx, (name, orig_im, cleaned_im) in enumerate(tiles):
        x0 = idx * cell_w
        o_fit = orig_im.copy()
        o_fit.thumbnail((cell_w - 10, cell_h - 30), Image.Resampling.LANCZOS)
        c_fit = cleaned_im.copy()
        c_fit.thumbnail((cell_w - 10, cell_h - 30), Image.Resampling.LANCZOS)
        sheet.paste(o_fit, (x0 + (cell_w - o_fit.width) // 2, 24), o_fit)
        sheet.paste(c_fit, (x0 + (cell_w - c_fit.width) // 2, cell_h + 34), c_fit)
        draw.text((x0 + 10, 6), f"BEFORE: {name}", fill=(255, 130, 140))
        draw.text((x0 + 10, cell_h + 16), f"AFTER:  {name}", fill=(120, 240, 160))

    sheet.save(COMPARE_PATH)
    print("Saved comparison sheet:", COMPARE_PATH)


if __name__ == "__main__":
    process_all()

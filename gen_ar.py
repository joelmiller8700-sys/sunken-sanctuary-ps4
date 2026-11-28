import sys
from PIL import Image, ImageDraw, ImageFont
import arabic_reshaper
try:
    from bidi.algorithm import get_display
except Exception:
    from bidi import get_display

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

ITEMS = [
    ("TITLE", "الملاذ الغارق", 92),
    ("SUBTITLE", "أسطورة حارس الأوراق", 42),
    ("M_PLAY", "ابدأ الرحلة", 44),
    ("M_CONT", "متابعة اللعب", 44),
    ("M_SETTINGS", "الإعدادات", 44),
    ("M_EXIT", "خروج", 44),
    ("P_RESUME", "استئناف اللعب", 44),
    ("P_MAP", "خريطة الملاذ", 44),
    ("P_INV", "الحقيبة والمهام", 44),
    ("P_SETTINGS", "الإعدادات", 44),
    ("P_MENU", "القائمة الرئيسية", 44),
    ("A_0", "المدخل القديم", 34),
    ("A_1", "الغابة الغارقة", 34),
    ("A_2", "الممر المغمور", 34),
    ("A_3", "المعبد المنسي", 34),
    ("A_4", "ساحة الحارس", 34),
    ("BOSS_NAME", "الحارس الغارق - The Drowned Warden", 32),
    ("BOSS_INTRO", "استيقظ حارس الأعماق!", 48),
    ("VICTORY", "تطهّر الملاذ الغارق!", 78),
    ("VICTORY_SUB", "لقد هزمت الحارس الغارق وأعدت النور للعالم", 44),
    ("DEAD", "سقط الحارس...", 64),
    ("KEY_GOT", "حصلت على مفتاح المعبد القديم!", 36),
    ("DOOR_OPEN", "انفتح باب المعبد المنسي!", 36),
    ("SECRET_GOT", "اكتشفت أثراً سرياً تحت الماء!", 36),
    ("HINT_TALK", "مثلث: تحدث", 26),
    ("HINT_DOOR", "يحتاج مفتاح المعبد", 28),
    ("NPC_0", "الروح القديمة: مربع هجوم خفيف، مثلث هجوم قوي، L1 صدّ، R2 قدرة الأوراق!", 30),
    ("NPC_1", "الشبح الحارس: اسبح بحرية في الممر المغمور واعثر على مفتاح المعبد المنسي!", 30),
    ("Q_TITLE", "المهمة الحالية", 36),
    ("Q_0", "استكشف الغابة الغارقة واعبر الممر المغمور", 32),
    ("Q_1", "اعثر على مفتاح المعبد وافتح البوابة القديمة", 32),
    ("Q_2", "اهزم الحارس الغارق في ساحة الحارس", 32),
    ("TAB_GFX", "الرسومات", 36),
    ("TAB_VID", "الفيديو", 36),
    ("TAB_AUD", "الصوت", 36),
    ("TAB_LANG", "اللغة", 36),
    ("G_GRASS", "كثافة العشب", 32),
    ("G_WORLD", "تفاصيل العالم", 32),
    ("G_WATER", "حركة المياه", 32),
    ("G_PART", "المؤثرات الجسيمية", 32),
    ("G_LIGHT", "جودة الإضاءة", 32),
    ("G_SHADOW", "جودة الظلال", 32),
    ("V_LOW", "جدا ضعيف", 30),
    ("LOW", "ضعيف", 30),
    ("MED", "متوسط", 30),
    ("ULTRA", "فائق", 30),
    ("V_FPS", "معدل الإطارات (FPS)", 34),
    ("V_BRIGHT", "السطوع", 34),
    ("V_RES", "الدقة: 1080p أصلية للتلفاز", 32),
    ("V_VSYNC", "V-Sync: مفعّل (PS4)", 32),
    ("AUD_M", "الصوت العام", 32),
    ("AUD_MUS", "مستوى الموسيقى", 32),
    ("AUD_SFX", "المؤثرات الصوتية", 32),
    ("AUD_AMB", "أصوات البيئة والمياه", 32),
    ("RESTORE", "استعادة الافتراضي", 32),
    ("BACK", "حفظ ورجوع", 32),
]


def load_font(size):
    try:
        return ImageFont.truetype(FONT, size, layout_engine=ImageFont.Layout.BASIC)
    except Exception:
        return ImageFont.truetype(FONT, size)


def render(text, size):
    try:
        shaped = get_display(arabic_reshaper.reshape(text), base_dir="R")
    except Exception:
        shaped = get_display(arabic_reshaper.reshape(text))
    font = load_font(size)
    probe = ImageDraw.Draw(Image.new("L", (8, 8), 0))
    l, t, r, b = probe.textbbox((0, 0), shaped, font=font)
    w, h = r - l + 4, b - t + 4
    img = Image.new("L", (w, h), 0)
    ImageDraw.Draw(img).text((2 - l, 2 - t), shaped, font=font, fill=255)
    px = img.load()
    rb = (w + 7) // 8
    data = []
    for y in range(h):
        for xb in range(rb):
            v = 0
            for bit in range(8):
                x = xb * 8 + bit
                if x < w and px[x, y] > 110:
                    v |= 0x80 >> bit
            data.append(v)
    return w, h, data


def main():
    out_path = sys.argv[1]
    lines = [
        "#pragma once",
        "struct ArImg { short w; short h; const unsigned char *bits; };",
    ]
    dims = []
    for i, (key, text, size) in enumerate(ITEMS):
        w, h, data = render(text, size)
        dims.append((w, h))
        lines.append("#define AR_%s %d" % (key, i))
        lines.append("static const unsigned char AR_BITS_%d[] = {%s};"
                     % (i, ",".join(str(b) for b in data)))
    lines.append("#define AR_COUNT %d" % len(ITEMS))
    lines.append("static const ArImg AR_IMGS[AR_COUNT] = {")
    for i, (w, h) in enumerate(dims):
        lines.append("  { %d, %d, AR_BITS_%d }," % (w, h, i))
    lines.append("};")
    with open(out_path, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("generated", len(ITEMS), "arabic strings")


main()

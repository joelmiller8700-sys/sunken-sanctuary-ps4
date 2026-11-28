import sys
from PIL import Image, ImageDraw, ImageFont
import arabic_reshaper
try:
    from bidi.algorithm import get_display
except Exception:
    from bidi import get_display

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

ITEMS = [
    ("TITLE", "الملاذ الغارق", 88),
    ("SUBTITLE", "رحلة حارس الأوراق", 40),
    ("PLAY", "بدء رحلة جديدة", 44),
    ("CONTINUE", "متابعة الرحلة", 44),
    ("SETTINGS", "الإعدادات", 44),
    ("CREDITS", "المصممون", 44),
    ("EXIT", "خروج", 44),
    ("RESUME", "استئناف اللعب", 42),
    ("MAP_QUEST", "الخريطة والمهام", 42),
    ("INV_STAT", "الحقيبة والحالة", 42),
    ("QUIT_MENU", "العودة للقائمة الرئيسية", 42),
    ("B_SETTINGS", "إعدادات اللعبة", 58),
    ("B_MAP", "خريطة الملاذ الغارق والمهام", 54),
    ("B_INV", "الحقيبة وحالة البطل", 54),
    ("B_CREDITS", "صُنعت بكل شغف", 56),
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
    ("VLOW", "جدا ضعيف", 30),
    ("LOW", "ضعيف", 30),
    ("MED", "متوسط", 30),
    ("ULTRA", "فائق", 30),
    ("V_FPS", "معدل الإطارات (FPS)", 34),
    ("V_BRIGHT", "السطوع", 34),
    ("V_RES", "الدقة: 1080p أصلية للتلفاز", 32),
    ("V_VSYNC", "V-Sync: مفعّل تلقائيا (PS4)", 32),
    ("A_MASTER", "الصوت العام", 32),
    ("A_MUSIC", "مستوى الموسيقى", 32),
    ("A_SFX", "المؤثرات الصوتية", 32),
    ("A_AMB", "أصوات البيئة والمياه", 32),
    ("RESTORE", "استعادة الافتراضي", 32),
    ("BACK", "رجوع", 34),
    ("HINT_UI", "X: اختيار   O: رجوع   L1/R1: تبديل القسم", 28),
    ("AREA0", "1. المدخل القديم - شجرة الروح", 32),
    ("AREA1", "2. الغابة الغارقة - جسر الجذور", 32),
    ("AREA2", "3. الممر المغمور - الأعماق المائية", 32),
    ("AREA3", "4. المعبد المنسي - كهف الكريستال", 32),
    ("AREA4", "5. ساحة الحارس - الملاذ الأخير", 32),
    ("BOSS_NAME", "الحارس الغارق - THE DROWNED WARDEN", 32),
    ("VICTORY", "تم تطهير الملاذ الغارق!", 72),
    ("VICTORY_SUB", "انتصرت على الحارس الغارق وأنقذت الغابة!", 42),
    ("DEFEAT", "سقطت في الأعماق...", 72),
    ("KEY_FOUND", "حصلت على مفتاح المعبد القديم!", 36),
    ("GATE_OPEN", "انفتحت بوابة ساحة الحارس!", 36),
    ("LORE_0", "نقش قديم: مربع هجوم خفيف، R2 هجوم ثقيل، L1 صدّ الهجمات!", 30),
    ("LORE_1", "نقش قديم: اعثر على مفتاح المعبد داخل كهف الكريستال!", 30),
    ("QUEST_0", "المهمة الرئيسية: اعبر المناطق الخمس واهزم الحارس الغارق", 32),
    ("QUEST_1", "المهمة الجانبية: اجمع 3 شظايا كريستال مخفية في الأعماق", 32),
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

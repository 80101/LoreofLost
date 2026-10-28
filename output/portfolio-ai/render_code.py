from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

OUT = Path(__file__).parent
ROOT = Path('C:/LoreofLost')
def render(name, source, start, end, title, notes):
    lines = (ROOT/source).read_text(encoding='utf-8-sig').splitlines()
    rows = [(i+1, lines[i].expandtabs(4)) for i in range(start-1,end)]
    # Remove common indentation only; source statements and comments are unchanged.
    indent = min(len(s)-len(s.lstrip()) for _,s in rows if s.strip())
    rows = [(i,s[indent:]) for i,s in rows]
    jp = ImageFont.truetype('C:/Windows/Fonts/meiryo.ttc', 28)
    heading = ImageFont.truetype('C:/Windows/Fonts/meiryob.ttc', 39)
    mono = ImageFont.truetype('C:/Windows/Fonts/consola.ttf', 25)
    w=1800
    h=185+len(rows)*41+len(notes)*48+50
    img=Image.new('RGB',(w,h),'#F4F7F6')
    d=ImageDraw.Draw(img)
    d.rectangle((0,0,w,100),fill='#183F36')
    d.text((42,22),title,font=heading,fill='white')
    d.text((42,118),f'{source}  |  L{start}–{end}  |  実コード抜粋',font=jp,fill='#41534D')
    y=177
    for n,s in rows:
        d.text((38,y),str(n),font=mono,fill='#83948F')
        font=jp if s.lstrip().startswith('//') else mono
        color='#4B815A' if s.lstrip().startswith('//') else '#152D27'
        d.text((116,y),s,font=font,fill=color)
        y+=41
    y+=20
    for note in notes:
        d.text((42,y),note,font=jp,fill='#145B46')
        y+=48
    img.save(OUT/name)

render('code-state-machine.png','system/AiStateMachine.cpp',47,52,
       '緊急条件を優先し、通常時は Utility AI の選択を採用',
       ['if：緊急条件が成立したら、その場で遷移先を返す。',
        '最後の return：緊急条件がなければ、採点で選んだ行動を採用する。'])
render('code-utility.png','system/AiUtility.cpp',180,203,
       '実行可能な行動を採点し、最大点の行動を選ぶ',
       ['CanChoose：実行できない行動を候補から外す。',
        'BaseScore × StyleWeight：状況評価にAIタイプごとの重みを掛ける。',
        '現在の行動に +0.05：僅差による行動の切り替わりを抑える。',
        '※ 改良型AIでは、この基本評価に別途、戦術評価を加えて選択する。'])

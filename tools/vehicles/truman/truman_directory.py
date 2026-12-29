"""Pack the forward and aft signs into the existing directory material."""
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
def pack_directory(folder):
    titles=['AFT PASSAGE','ISLAND ACCESS','DECK SERVICES','RADIO CENTRAL','AIR WING PLANNING',
            'WEATHER ANALYSIS','FLAG CONFERENCE',"CAPTAIN'S READY ROOM",'SIGNAL OFFICE','EXTERIOR GALLERY']
    atlas=Image.new('RGB',(3072,3200))
    for i,title in enumerate(titles):
        atlas.paste(Image.open(folder/f'level{i}.png'),(0,i*320))
        panel=Image.new('RGB',(1024,320),['#24504f','#893d28','#805427'][i%3])
        d=ImageDraw.Draw(panel)
        d.rounded_rectangle((7,7,1016,312),17,outline='#ece8d5',width=5)
        for y,label,size in [(92,title,74),(232,'CVN 75    /    '+(f'{i:02}    AFT' if 2<=i<=8 else ['<   STAIRS','FLIGHT DECK'][i] if i<2 else 'WATCH YOUR STEP'),49)]:
            font=ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',size)
            d.text((512,y),label,anchor='mm',font=font,fill='#f2eddf')
        atlas.paste(panel,(1024,i*320))
    # Fixed reference placards. Live information stays on the instrument screens.
    cards=[
        ('DAMAGE CONTROL','FIRE STATION','CO2   /   PORTABLE'),
        ('ELECTRICAL','DISTRIBUTION','KEEP CLEAR'),
        ('DECK SERVICES','TURNOVER','TOW BARS    /    CHOCKS    /    CHAINS'),
        ('RADIO CENTRAL','WATCH CIRCUIT','BRIDGE    /    AIR OPS    /    FLAG'),
        ('AIR WING','BRIEFING SEQUENCE','WEATHER     •     LAUNCH     •     RECOVERY'),
        ('METEOROLOGY','OBSERVATION LOG','WIND    /    VISIBILITY    /    SEA STATE'),
        ('FLAG STAFF','DAILY BRIEF','TRACKS    /    FORMATION    /    AIR PLAN'),
        ('CVN 75','USS HARRY S. TRUMAN','COMMANDING OFFICER'),
        ('SIGNAL OFFICE','VISUAL SIGNALS','FLAGS    /    LIGHT    /    SEMAPHORE'),
        ('ISLAND','STAIRS','<    FORWARD')]
    font=lambda h:ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',h)
    for i,(top,title,detail) in enumerate(cards):
        bg,fg=[('#842b23','#fff6df'),('#ebb749','#171f26'),('#173540','#dce7e3')][min(2,i)]
        if i==7:bg,fg='#182636','#eec77b'
        d=ImageDraw.Draw(atlas)
        y=i*320
        d.rectangle((2048,y,3071,y+319),fill=bg)
        d.rounded_rectangle((2060,y+12,3059,y+307),15,outline=fg,width=3)
        for h,t,size in [(68,top,42),(157,title,76),(247,detail,39)]:
            d.text((2560,y+h),t,font=font(size),anchor='mm',fill=fg)
    atlas.save(folder/'directory.png')
if __name__=='__main__':pack_directory(Path('vehicles/Truman'))

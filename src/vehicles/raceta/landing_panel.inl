// Use the full display height for touch targets, including in Forward layout.
d.compact=false;
auto caption=[&](double x,double y,string s,unsigned ink,int size=16){
    mid(sx(x),y,s,ink,narrow?size-3:size);
};
auto keyBox=[&](double x,double w,string s,unsigned ink){
    d.box(sx(x),246,sw(w),42,0x123449);d.box(sx(x),246,sw(w),2,ink);
    caption(x+w/2,268,s,ink,17);
};
caption(149,60,"LANDING SURVEY",cyan,19);
caption(149,96,fmt(clearanceM)+" M AGL",white);
caption(149,126,fmt(speed,1)+" M/S",speed>150?red:speed>20?gold:green);
caption(149,161,"N UP / "+to_string(survey.pitchM)+" M STEP",lilac);
caption(149,193,validSurvey()?to_string(survey.done)+" / 99":"SCAN PAUSED",cyan);
caption(149,220,"RADAR / 25 KM",gold,14);
bool ready=validSurvey();
int choice=survey.selected;
for(int i=0;i<99;i++){
    auto &cell=survey.cells[i];
    double x=314+(i%11)*52,y=42+(i/11)*22;
    unsigned c=!ready||i>=survey.done?0x142838:cell.state==PadReport::Level?
        (cell.span<.32?0x159974:0x176955):cell.state==PadReport::Uneven?0x85502b:cell.state==PadReport::Recon?0x275cac:
        cell.state==PadReport::Out?0x080e13:cell.state==PadReport::Masked?0x493659:0x762637;
    if(choice==i)d.box(sx(x-1),y-1,sw(52),22,white);
    d.box(sx(x+1),y+1,sw(48),18,c);
}
if(ready){
    double scale=(bodyRadius(origin.planet)*rad)/survey.pitchM;
    double east=remainder(origin.lon-survey.lon,360.)*cos(origin.lat*rad)*scale;
    double north=(origin.lat-survey.lat)*scale;
    d.ring(sx(600+52*east),141-22*north,5,cyan,2);
}
if(ready&&choice>=0){
    auto &cell=survey.cells[choice];
    bool level=cell.state==PadReport::Level;
    const char* status[]={"WAIT","LEVEL","UNEVEN","EXCLUDED","OUT OF BEAM","MASKED","RECON ONLY"};
    caption(1045,61,status[cell.state],level?green:cell.state==PadReport::Recon?cyan:red,18);
    if(cell.eligible()||cell.state==PadReport::Uneven){
        caption(1045,94,"SLOPE "+fmt(cell.slope,2)+" DEG",white);
        caption(1045,125,"RELIEF "+fmt(cell.span,2)+" M",white);
    }
    caption(1045,157,"LAT "+fmt(cell.lat,5),cyan);
    caption(1045,189,"LON "+fmt(cell.lon,5),cyan);
    caption(1045,220,lengthText(cell.range)+" / RES "+fmt(cell.spot,1)+" M",gold,14);
}else{
    caption(1045,62,"GREEN / LEVEL",green);
    caption(1045,97,"AMBER / ROUGH",gold);
    caption(1045,132,"BLUE / RECON",cyan);
    caption(1045,168,"PURPLE / MASKED",lilac);
    caption(1045,208,"SELECT A CELL",cyan);
}
keyBox(8,280,"BACK",cyan);
keyBox(310,275,!survey.wide?"WIDE SCAN":"NEAR SCAN",cyan);
keyBox(600,280,"NEXT SITE",cyan);
keyBox(895,298,"USE SITE",ready&&choice>=0&&survey.cells[choice].eligible()?green:muted);
if(!ready){
    d.box(sx(322),103,sw(556),70,black);
    caption(600,123,"30 M - 25 KM AGL",gold);
    caption(600,152,"BELOW 150 M/S / SCAN AGAIN",white);
}

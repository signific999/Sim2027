// Synthetic pressure and load estimates in a nonrotating atmosphere.
// This display has no actuator path. Orbit hold remains a pilot command.
const auto column=nav::giantColumn(origin.planet);
if(column.scale>0){
    const double threshold=column.crossing(r0,mu,energy,maxQPa);
    const double qPeri=column.q(peri,r0,mu,energy);
    const bool intercept=peri<=0,over=intercept||qPeri>=maxQPa;
    const bool rings=origin.planet==Body::Saturn && peri<1.4*r0;
    auto kpa=[&](double q){
        return q<10?string("<0.01 KPA"):q>=1e6?fmt(q/1e6,1)+" MPA":fmt(q/1000.,2)+" KPA";
    };
    label(18,"01   /   ONE BAR DATUM");
    row(18,96,265,"ALT",lengthText(origin.alt),cyan);
    row(18,132,265,"PERI",intercept?"INTERCEPT":lengthText(peri),over?red:white);
    row(18,168,265,"RADIAL",rateText(vs),white);
    row(18,204,265,"SCALE H",lengthText(column.scale),lilac);
    row(18,240,265,"P EST",origin.alt<0?"--":kpa(column.pressure(origin.alt)),gold);
    label(917,"02   /   DYNAMIC LOAD");
    row(918,96,257,"Q NOW",origin.alt<0?"--":kpa(.5*column.density(origin.alt)*speed*speed));
    row(918,132,257,"Q PERI",intercept?"--":kpa(qPeri),over?red:white);
    row(918,168,257,"Q LIMIT",kpa(maxQPa),gold);
    row(918,204,257,"Q ALT",threshold>0?lengthText(threshold):"--",gold);
    row(918,240,257,"MARGIN",threshold>0?lengthText(peri-threshold):"--",over?red:cyan);
    mid(600,63,"ORBIT ONLY   /   NO SOLID SURFACE",gold,19);
    mid(600,106,intercept?"ONE BAR INTERCEPT":over?"PERIAPSIS LOAD HIGH":
        rings?"CHECK RING PLANE":"SKIM ESTIMATE ONLY",over||rings?red:cyan,22);
    mid(600,145,"TWO BODY   /   STATIC GAS",white,15);
    mid(600,175,"HEATING AND WIND EXCLUDED",gold,15);
    mid(600,207,origin.planet==Body::Saturn?"RING CROSSINGS NOT MODELLED":"NO ENTRY GUIDANCE",muted,15);
}else mid(600,120,"ORBIT ONLY   /   NO SOLID SURFACE",gold,20);
action("O   /   ORBIT HOLD");

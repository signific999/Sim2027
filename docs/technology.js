// Standalone teaching diagrams. All values come from bounded local range inputs.
(() => {
  const gold = '#ffb45a', blue = '#80d5ff', white = '#e7eef5';
  const text = (x,y,label,color=white,anchor='start') =>
    `<text x="${x}" y="${y}" fill="${color}" text-anchor="${anchor}">${label}</text>`;
  const line = (x,y,u,v,color,dash='') =>
    `<line x1="${x}" y1="${y}" x2="${u}" y2="${v}" stroke="${color}" stroke-width="2" stroke-dasharray="${dash}"/>`;
  function arrow(x,y,u,v,color) {
    const angle = Math.atan2(v-y,u-x)*180/Math.PI;
    return line(x,y,u,v,color)+`<path d="M0 0 L-11 -5 V5 Z" fill="${color}" transform="translate(${u} ${v}) rotate(${angle})"/>`;
  }
  function motion(bank,speed) {
    const a = bank*Math.PI/180, lift = (speed/60)**2, up = lift*Math.cos(a);
    const x = 218, y = 145, scale = 108/Math.max(1.4,lift);
    const u = x+scale*lift*Math.sin(a), v = y-scale*up;
    const svg = line(0,y,480,y,'#344c65','5 6')+
      line(x,v,u,v,blue,'4 4')+line(x,y,x,v,blue,'4 4')+
      arrow(x,y,x,y+scale,white)+arrow(x,y,u,v,gold)+
      `<g transform="translate(${x} ${y}) rotate(${bank})" fill="#a7bccc">
      <path d="M-110 -7 L-102 -9 -18 -4 -4 -5 -2 -25 2 -25 4 -5 18 -4 102 -9 110 -7 13 5 -13 5Z"/>
      <circle r="13" fill="#dce7ee"/><path fill="#365168" d="M-8 -3 Q0 -14 8 -3Z"/>
      <circle cx="-42" cy="2" r="6"/><circle cx="42" cy="2" r="6"/></g>`+
      text(14,26,'Upward lift',blue)+text(14,50,(100*up).toFixed(0)+'% of weight',blue)+
      text(466,26,'Total lift',gold,'end')+text(466,50,lift.toFixed(2)+' × weight',gold,'end')+
      text(466,244,'Weight ↓',white,'end');
    const result = Math.abs(up-1)<.005 ? 'Upward lift balances weight.' :
      'Upward lift is '+Math.round(Math.abs(1-up)*100)+'% '+(up>1?'above':'below')+' weight.';
    return [svg,[bank+'°',speed+' m/s'],result+' '+(bank?'Part of the lift turns the aircraft.':'The wings are level.')];
  }

  function orbits(alt,pct) {
    const radius=6371, r=radius+alt, mu=9.80665/1000*radius**2;
    const ratio=pct/100, e=ratio**2-1, speed=ratio*Math.sqrt(mu/r);
    const low=e<0 ? r*(1+e)/(1-e) : r;
    const high=e>=1 ? Infinity : e>0 ? r*(1+e)/(1-e) : r;
    // Fit the whole ellipse until doing so would make Earth too small to read.
    const extent = Math.min(high, 3*r);
    const scale=206/(extent+r);
    const cx=240, cy=34+scale*r;
    // Polar conic in the orbital plane. A negative signed eccentricity starts at apoapsis.
    const stop=low<=radius ? Math.acos((r*(1+e)/radius-1)/e) : 2*Math.PI;
    let path='', x, y;
    for(let i=0;i<=480;i++) {
      const angle=stop*i/480, denom=1+e*Math.cos(angle);
      if(denom<=0) break;
      const rho=scale*r*(1+e)/denom;
      x=cx+rho*Math.sin(angle); y=cy-rho*Math.cos(angle);
      path+=(i?'L':'M')+x.toFixed(2)+' '+y.toFixed(2);
      if(e>=1 && rho>420) break;
    }
    const kind=low<=radius?'Surface impact':e>=1?'Escape path':e===0?'Circular orbit':'Elliptical orbit';
    const svg=`<circle cx="${cx}" cy="${cy}" r="${radius*scale}" fill="#184360" stroke="${blue}"/>
      <circle cx="${cx}" cy="${cy}" r="${r*scale}" fill="none" stroke="#94a8b9" stroke-dasharray="4 5"/>
      <path d="${path}" fill="none" stroke="${gold}" stroke-width="3"/>
      <circle cx="${cx}" cy="${cy-r*scale}" r="5" fill="${white}"/>`+
      arrow(cx,cy-r*scale,cx+ratio*62,cy-r*scale,white)+
      text(cx,cy+5,'Earth',white,'middle')+text(12,23,kind,gold)+text(468,23,speed.toFixed(2)+' km/s',white,'end')+
      (low<=radius?`<circle cx="${x}" cy="${y}" r="5" fill="#ff765d"/>`:'');
    const result=low<=radius?'The path reaches Earth before completing a lap.':
      e>=1?'The spacecraft has enough speed to escape Earth in this model.':
      e===0?'Altitude stays constant. One orbit takes '+Math.round(2*Math.PI*r/speed/60)+' minutes.':
      'Altitude ranges from '+Math.round(low-radius).toLocaleString('en-US')+' to '+Math.round(high-radius).toLocaleString('en-US')+' km.';
    return [svg,[alt.toLocaleString('en-US')+' km',pct+'%'],result];
  }

  function streaming(rate,budget) {
    const seconds=budget>=12000?2.25:budget>=5500?1.75:1.25;
    const forecast=Math.max(0,3000-rate*seconds), y=48+(3000-forecast)*.053;
    let svg='';
    for(let i=0;i<=3;i++){
      const h=48+i*53;
      svg+=line(86,h,464,h,'#344c65','3 5')+text(74,h+5,(3-i)*1000+' m',white,'end');
    }
    svg+=`<path fill="#25485a" d="M0 230L92 211 145 207 191 178 220 202 279 199 325 207 375 173 480 216V262H0Z"/>
      <path fill="#488077" d="M0 238L100 221 162 212 224 224 301 208 375 222 439 204 480 228V262H0Z"/>
      <path fill="${white}" d="M90 46l28 -1 14 -15h7l-7 15 18 1 7 -6h4l-3 9 -8 2 -20 1 -14 9h-6l7 -9 -27 -2Z"/>
      <circle cx="354" cy="${y}" r="6" fill="${gold}"/>`+
      line(158,48,354,y,gold,'6 4')+line(354,y,354,207,gold,'3 4')+
      text(86,21,'Now')+text(464,21,'Forecast +'+seconds.toFixed(2)+' s',gold,'end')+
      text(240,248,'Illustrative terrain',white,'middle');
    return [svg,[rate+' m/s',budget.toLocaleString('en-US')+' MiB'],
      'Forecast altitude '+Math.round(forecast).toLocaleString('en-US')+' m. '+(rate?'The forecast drops '+(3000-Math.round(forecast)).toLocaleString('en-US')+' m below the aircraft.':'Level flight keeps the forecast at the current height.')];
  }

  for(const form of document.querySelectorAll('[data-lab]')){
    const draw={motion,orbits,streaming}[form.dataset.lab];
    const inputs=[...form.querySelectorAll('input')];
    function update(){
      const [svg,values,result]=draw(...inputs.map(input=>input.valueAsNumber));
      form.querySelector('svg').innerHTML=svg;
      form.querySelectorAll('output').forEach((out,i)=>out.value=values[i]);
      form.querySelector('.reading').textContent=result;
    }
    form.addEventListener('input',update);
    form.addEventListener('reset',()=>requestAnimationFrame(update));
    update();
  }
})();

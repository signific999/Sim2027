"""Render-only compartments. Author in the same metre coordinates as the fit-out."""
def ship_visibility():
    detail=config.find('ShipDetail')
    for old in detail.findall('Visibility'):detail.remove(old)
    graph=ET.SubElement(detail,'Visibility')
    def bounds(x,y,z,w,d,h):
        return dict(zip(('Forward','Port','Up','Length','Width','Height'),
                        (str(round(v,5)) for v in (y-9*K,-x-9.14*K,z+10.4604*K,d,w,h))))
    def cell(name,x1,x2,y1,y2,z1,z2):
        ET.SubElement(graph,'Box',Name=name,**bounds((x1+x2)/2,(y1+y2)/2,(z1+z2)/2,x2-x1,y2-y1,z2-z1))
    def link(a,b,*box,near=0):
        ET.SubElement(graph,'Portal',A=a,B=b,Near=str(near),**bounds(*box))
    def group(name,cells,range_m=0,shadow=True):
        ET.SubElement(graph,'Group',Name=name,Cells=cells,Metres=str(range_m),Shadow=str(shadow).lower())
    # Adjacent boxes overlap at the thresholds. The engine pads portals for both eyes.
    cell('Stairs',.31,3.21,-11.48,-5.31,-18.18,5.06)
    cell('Stairs',-1.89,.31,-6.93,-4.89,deck,deck+2.28)
    cell('Passage',-20.55,.31,-6.84,-5.46,-18.18,-15.85)
    cell('Turn',-20.55,-19.15,-9.77,-6.84,-18.18,-15.85)
    cell('Lower',-23.45,-20.55,-14.4,-8.3,-30.68,-15.8)
    cell('Signal',-1.4,.31,-11.17,-5.39,2.66,5.26)
    # Only the enclosed central bay. Outboard lift platforms retain exterior views.
    cell('Hangar',-54,-23.5,-103,130,-30.7,-19.12)
    link('Stairs','Passage',.31,-6.1,-17.09,.12,1.52,2.18)
    link('Passage','Turn',-19.85,-6.84,-17.04,1.42,.1,2.32)
    link('Turn','Lower',-20.55,-9.02,-17.09,.12,1.52,2.18)
    link('Lower','Hangar',-23.45,-9.02,-29.58,.15,1.21,2.2)
    link('Signal','Stairs',.31,-6.1,3.77,.14,1.57,2.24)
    link('Signal','Outside',-.71,-9.03,5.22,1.43,4.34,.12)
    link('Stairs','Outside',-1.92,-5.52,deck+1.15,.18,1.15,2.34)
    for i,z in enumerate([deck,-12.15,-9.13,-6.08,-2.72,0,2.66],2):
        room='Room'+str(i)
        cell(room,-1.55,6.08 if i<6 else {6:8.84,7:8.87,8:3.25}[i],-5.32,1.54,z,z+2.4)
        if i>=6:
            cell(room,-4.7 if i<8 else -5.16,3.25,-1.92,2.58 if i<8 else 1.51,z,z+2.4)
            if i==7:cell(room,8.86,10.86,-5.23,-2.41,0,2.4)
            # Banks of forward windows and the two wings, including gallery exits.
            for x,y,w,d in [(1.7,2.64,14,1.8),(-5,.02,1.3,5),(9.65,-1.7,2.7,8)]:
                link(room,'Outside',x,y,z+1.58,w,d,1.86)
        link('Stairs',room,1.76,-5.4,z+1.12,1.52,.22,2.25)
        if i!=7:group('IslandRoom'+str(i),room)
        if i!=7:group('ConsoleTrim'+str(i),room,24,False)
        aft='Aft'+str(i);cabin='Cabin'+str(i)
        cell(aft,3.21,6.02,-11.55,-5.39,z,z+2.37)
        if i in (2,6,7):cell(aft,-1.59,.31,-11.55,-7.12 if i==2 else -5.43,z,z+2.37)
        cell(aft,-1.59,6.02,-13.44,-11.55,z,z+2.37)
        cell(aft,-1.59,.085,-19.27,-13.44,z,z+2.37)
        cell(aft,3.355,6.02,-19.27,-13.44,z,z+2.37)
        cell(aft,-.94,6.02,-21.65,-19.27,z,z+2.37)
        cell(aft,1.12,6.02,-26.25,-21.65,z,z+2.37)
        cell(cabin,.085,3.355,-19.27,-13.44,z,z+2.37)
        link('Stairs',aft,3.21,-6.1,z+1.12,.17,1.54,2.24)
        if i in (6,7):link('Stairs',aft,.31,-6.1,z+1.12,.17,1.54,2.24)
        for x in (.085,3.355):link(aft,cabin,x,-14.68,z+1.1,.13,1.16,2.18)
        for x,y in aft_entries.get(i,[]):link(aft,'Outside',x,y,z+1.1,.65,1.24,2.2,near=3.5)
        for j in range(len(aft_entries.get(i,[]))):
            group(f'AftHatch{i}_{j}','Outside '+aft)
        group('AftPass'+str(i),aft)
        group('AftRoom'+str(i),cabin)
        group('AftTrim'+str(i),cabin,18,False)
    cell('Lookout',-5.2,-1.55,-1.4,1.04,-6.08,-3.4)
    link('Room5','Lookout',-1.74,-1.21,-5,.54,1.38,2.18)
    link('Lookout','Outside',-4.6,-.26,-4.17,2.6,5,1.46)
    group('AftFrames','Outside Aft2 Aft6 Aft7 Aft8')
    group('AftRails','Outside',shadow=False)
    group('LookoutFit','Lookout Room5')
    group('IslandHatch','Stairs Outside')
    group('Companionway','Stairs')
    group('SignalAccess','Signal')
    group('HangarPassage','Passage Turn')
    group('LowerCompanion','Lower Hangar')
    group('HangarHidden','Hangar')
    group('HangarTrim','Lower Hangar',24,False)
    group('BridgeHidden','Room7',95)
    group('BridgeFittings','Room7',42,False)
    group('BridgeRepeaters','Room7',42,False)
    for item in detail.find('Nodes'):
        name=item.get('Name')
        if name.startswith(('Wiper','Pendant')):group(name,'Outside')
        if name.startswith('DeckToken'):group(name,'Room2',15,False)
        if name.startswith('BridgeDigit') or name in ('RudderRepeater','HelmIndex','OrderIndex','TurnIndex','ShaftNeedle','CompassCard','panel_buttons_on'):
            group(name,'Room7',36,False)
        if name in ('HelmWheel','OrderLever'):group(name,'Room7',75)
    # Do not tie any structural shell, animated hatch, elevator or glass to a prop LOD.
    for name in ('crew','DeckOutfit','IslandFrames'):
        group(name,'Outside')
ship_visibility()

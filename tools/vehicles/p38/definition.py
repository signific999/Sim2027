"""Upgrade the saved PCFS definition and keep the original in source/."""
import xml.etree.ElementTree as ET
from pathlib import Path
from copy import deepcopy
from fit import LEGS, EYE_Z, LEG_TIMES, DOOR_TIMES
home=Path(__file__).resolve().parents[3]/'vehicles/P38'
doc=ET.parse(home/'source/P-38.xml')
r=doc.getroot()
r.set("SoundProfile","TurboV12")
structure=ET.SubElement(r,'Structure')
for side,y in [('Left','5.96'),('Right','-5.96')]:
    ET.SubElement(structure,'Aileron',Id=side.lower()+'Aileron',Section=side+'Aileron',
                  CenterM=f'-0.86 {y} 0.52',MassKg='12',SpanM='2.79',ChordM='0.54')
def leaf(role,section,center,mass,span,chord):
    ET.SubElement(structure,role,Id=section[0].lower()+section[1:],Section=section,
                  CenterM=center,MassKg=str(mass),SpanM=str(span),ChordM=str(chord))
leaf('Elevator','Elevator','-6.86 0 0.61',17,4.48,.68)
leaf('GearDoor','FrontGearDoor','1.35 0 -0.62',4,2.27,.33)
for side,sign in [('Left',''),('Right','-')]:
    leaf('Rudder',side+'Rudder',f'-7.15 {sign}2.4 0.96',8,1.97,.59)
    leaf('Flap','FlapsOuter'+side,f'-1.0 {sign}3.81 0.26',7,1.51,.82)
    leaf('Flap','FlapsInner'+side,f'-1.5 {sign}1.05 0',8,1.63,.85)
    for door,y in [('L',2.59 if side=='Left' else 2.21),('R',2.21 if side=='Left' else 2.59)]:
        leaf('GearDoor',side+door+'GearDoor',f'-1.36 {sign}{y} -0.24',5,2.72,.67)
    ET.SubElement(structure,'Wing',Id=side.lower()+'OuterWing',Mesh='0',DetailMesh='1',CutM=sign+'4.58',
                  CenterM=f'-0.28 {sign}6.0 0.53',MassKg='78',SpanM='3.31',ChordM='1.13',AreaFraction='0.31')
damage=ET.SubElement(r,'DamageModel',wingRoot='0.7',tailStart='-4',engineStart='0.35',nacelleRadius='0.68')
for key,role in [('leftWing','Port'),('rightWing','Starboard'),('tail','Tail'),('body','Center'),
                 ('leftEngine','PortEngine'),('rightEngine','StarboardEngine')]:
    ET.SubElement(damage,'Component',Id=key,Role=role)
# P-38J 43-28392, 60 inHg rating. See apps/FlightLab/p38_calibration.py.
# Aggregate wing fit to clean and extended power-off stall speeds.
ET.SubElement(r,'FlightDynamics',Cd0='0.0277',LiftSlope='8.4',MaxLift='2.25',FlapMaxLift='0.94')
for motor in r.findall("Motors/Motors/XMLMotor[@Type='TurboPistonEngine']"):
    motor.find('MaxRPM').text='3000'
    motor.find('CriticalAltitudeFt').text='24000'
    # The 20 samples span 0..10000 rpm. Bracket 3000 rpm at ~1473 net hp.
    for sample in motor.findall('Torque/TorqueCurve/float')[5:7]:
        sample.text='3620'
for wheel,leg in zip(r.findall('Chassis/Wheels/XMLWheel'),LEGS,strict=True):
    assert wheel.get('ParentObject')=='p38axe'+leg.key+'H'
    wheel.attrib.update(MeshFile='P38Wheel.fbx',Radius=str(leg.diameter/2),Width=str(leg.width),
                        SuspensionNode='p38axe'+leg.key+'B')
    if leg.key=='A':
        wheel.attrib.update(CenterOnRetract='true',CorneringSlope='3')
    else:
        # Equal spring rates on the two identical main units.
        wheel.find('SuspensionStiffness').text='365000'
        wheel.attrib.update(CorneringSlope='18',BrakeGripLimit='0.74')
    x,y,z=leg.arm
    for key,value in zip('XYZ',(-y,z,x)):
        wheel.find('Position/'+key).text=f'{value/304.8:.9f}'
r.attrib.update(CompanionORM="true",NormalMapFormat="OpenGL",GlassReflection="0.42",GlassRoughness="0.85",
                GlassAbsorption="0.003",GaugeReflection="0.17",
                OuterGlassNodes="p38vitrecanope;p38vitrefenD;p38vitrefenG;p38vitres",
                GaugeGlassNodes="aivitre;turnvitre;compassvitre;clockvitre;psivitre;fuelvitre;ammetervitre;P38.Crystals")
for m in ['P38.Luminous','P38.Secondary','Material_150','Material_160','Material_175',
          'Material_152','Material_153','Material_154','Material_162','Material_163','Material_164','Material_177']:
    ET.SubElement(r.find('MaterialsAlphaEmissive'),'string').text=m
# The upgraded combiner is part of the cockpit mesh. Keep the old auxiliary export on disk.
meshes=r.find('MeshList')
mesh=meshes[1]
mesh.set('Filename','P38-detail.fbx')
mesh.set('ViewRange','140')
seat=r.find('.//XMLOperatorPosition')
seat.find('VRLocation/Y').text=str(EYE_Z/304.8)
seat.find('Location/Y').text=str((EYE_Z-14)/304.8)
groups=r.find('Controls/Groups')
sections=r.find('Controls/Sections')
def section(name):return sections.find("./*[@Name='%s']"%name)
def group(name):return groups.find("./*[@Name='%s']"%name)
def calibrate(k,gain,offset,low,high):
    s=section(k)
    for old in s.findall('VisualMap'):s.remove(old)
    for key,val in zip(('Gain','Offset','Min','Max'),(gain,offset,low,high)):
        s.find(key).text=str(val)
def drive(name,source,i,links):
    g=deepcopy(group('Throttle'))
    g.attrib.update(Name=name,Source=source,SourceIndex=str(i))
    g.find('Sections').clear()
    for k in links:ET.SubElement(g.find('Sections'),'XMLAxisGroupSections',SectionName=k,Scaler="1",Relative="false")
    groups.append(g)
def copy_control(k,node,gain,offset,low,high):
    s=deepcopy(section('ThrottleLeverL'))
    s.set('Name',k)
    s.find('NodeNames/*').set('Name',node)
    sections.append(s)
    calibrate(k,gain,offset,low,high)
for i,side in enumerate('LR'):
    drive('Power'+side,'PropThrottle',i,['Throttle'+side,'ThrottleLever'+side])
    drive('Governor'+side,'PropGovernorLever',i,['prop-lever-'+side,'prop-speed-'+side])
    drive('Mixture'+side,'PropMixture',i,['mixture-'+side])
    copy_control('mixture-'+side,'throttlepropellermanette'+str(i+1),-60,0,-60,0)
    calibrate('RPM'+str(i+1),-.075,150,-150,150)
    calibrate('MP'+str(i+1),-4.5,190,-150,145)
    foil=r.findall('.//XMLAirfoil')[i]
    foil.find('Propeller/Map').text='Piston'
    # Align the physical thrust line with the spinner centre, in legacy feet.
    foil.find('Position/X').text=str((-1 if i==0 else 1)*7.8797026)
    blades=r.findall('.//Transmission/VisualNodes')[i]
    blades.clear()
    for j in range(3):ET.SubElement(blades,'string').text='p38helice'+'GD'[i]+str(j)
# Disk.turn already includes the sign of the transmission ratio.
calibrate('RightProp',360,0,-360,360)
# Native control roles are determined by foil name. Outer-wing and fin
# trailing edges otherwise count as flaps, reversing the aggregate roll command.
for foil in r.findall('.//XMLAirfoil'):
    name=foil.get('Name')
    if name.endswith('OuterWing'):foil.set('Name',name+'Aileron')
    if name.endswith('VStab'):foil.set('Name',name+'Rudder')
calibrate('ASI',-.58,145,-145,145)
calibrate('VSI',-.025,90,-60,240)
calibrate('PitchMeter',-4,120,-120,120)
calibrate('PitchIndicator',-.0025,0,-.066,.066)
calibrate('fuelneedle1',-240/2460,120,-120,120)
group('Fuel').attrib.update(Source="FuelQty",SourceIndex="-1")
calibrate('Compass',1,0,0,360)
section('Compass').find('RotationType').text='ZAxis'
copy_control('TurnPointer','turnneedle',-8,0,-38,38)
section('TurnPointer').find('RotationType').text='ZAxis'
drive('TurnRateIndicator','BodyTurnRate',0,['TurnPointer'])
copy_control('SlipBall','turnball',-.004,0,-.062,.062)
section('SlipBall').find('Behavior').text='Translate'
drive('SlipIndicator','SideslipAngle',0,['SlipBall'])
# Keep the rudders independent of the ground-speed steering schedule.
rudders=group('Rudders').find('Sections')
rudders.remove(rudders.find("*[@SectionName='NoseWheel']"))
drive('NoseWheelSteering','TaxiSteering',0,['NoseWheel'])
nose=section('NoseWheel')
nose.find('Exponent').text='1.65'
nose.find('Squared').text='false'
nose.find('Inertia').text='0.025'
nose.find('Damping').text='12'
for brake in ('BrakesLeft','BrakesRight'):
    section(brake).find('Exponent').text='1.2'
for k in ('Throttle','ThrottleLeverL','ThrottleLeverR','PropSpeed'):groups.remove(group(k))
copy_control('FlapHandle','flapsmanetteflaps',-55,0,-55,0)
copy_control('GearHandle','throttlegearmanette',-32,0,-64,0)
for g,k in [('Flaps','FlapHandle'),('Gear','GearHandle')]:
    ET.SubElement(group(g).find('Sections'),'XMLAxisGroupSections',SectionName=k,Scaler="1",Relative="false")
# The lower fork now steers about the axle and travels with the suspension.
group('Rudders').find('Sections').remove(group('Rudders').find("Sections/*[@SectionName='NoseGearLowStrut']"))
sections.remove(section('NoseGearLowStrut'))
for name,leg in zip(['NoseGear','LeftGear','RightGear'],LEGS):
    calibrate(name,-leg.angle,0,-leg.angle,0)
# Hold the doors open while the legs are extended and throughout the sweep.
for link in group('GearDoors').find('Sections'):
    s=section(link.get('SectionName'))
    vm=ET.SubElement(s,'VisualMap')
    ET.SubElement(vm,'Enabled').text='true'
    pts=ET.SubElement(vm,'Points')
    for t in [0,*DOOR_TIMES]:
        ET.SubElement(pts,'Point',Input=str(t),Output='0' if t==2 else s.findtext('Gain'))
for link in group('Gear').find('Sections'):
    s=section(link.get('SectionName'))
    vm=ET.SubElement(s,'VisualMap')
    ET.SubElement(vm,'Enabled').text='true'
    pts=ET.SubElement(vm,'Points')
    for t in [0,*LEG_TIMES,2]:
        ET.SubElement(pts,'Point',Input=str(t),Output='0' if t<1 else s.findtext('Gain'))
r.find(".//XMLActuator[Name='GearDoors']").set('Value','0')
# Practice load included in the existing operating weight, as on the Mustang.
profile=ET.Element('FixedGuns',RateHz='12',SpeedMps='838.2',TracerEvery='3',ExpendedKg='0.112')
r.find('Weapons').insert(0,profile)
# Shared trigger, independent cyclic rates. Illustrative mechanical variation.
for gun,hz in [('NoseGun1','12'),('NoseGun2','11.73'),('NoseGun3','11.6'),('NoseGun4','11.87')]:
    ET.SubElement(profile,'Belt',Gun=gun,RateHz=hz,Rounds='500')
ET.SubElement(profile,'Belt',Gun='NoseGun5',Rounds='150',Group='Cannon',
              RateHz='10',SpeedMps='850',TracerEvery='2',ExpendedKg='0.255')
ET.indent(doc,space='  ')
doc.write(home/'P-38.veh',encoding='utf-8',xml_declaration=True)

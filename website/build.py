"""Regenerate GitHub Pages from the repository root with python website/build.py."""
from pathlib import Path
from html import escape
from worlds import systems, giants
root=Path(__file__).resolve().parents[1]/'docs'
repo='https://github.com/signific999/Sim2027'
release=repo+'-Content/releases/tag/rc9-001'
# Slug, category, title, type, description, second paragraph, field exercise, screenshots
fleet=[
('f14b','Air','F-14B Tomcat','Variable-sweep fighter',
'The Tomcat changes shape in flight. Watch the wings fold aft against the twin tails, then compare the span with the aircraft on the ground.',
'The simulator moves the wingtip contact points with the sweep. Separate front and rear seats give you two ways to follow a flight. The runway profile starts with both engines running, flaps down and the parking brake engaged.',
'Choose the runway start and release the parking brake with P. Compare the takeoff configuration with the Fast and Clean airborne start.',
'jet:Over Salt Lake Valley|pilot:Front cockpit|sweep:Swept wings|jet-ground:On the runway'),
('f15d','Air','F-15D Eagle','Twin-engine fighter',
'Fly the Eagle from Salt Lake City International, with the Wasatch Range on one side of the valley and open water on the other.',
'The two start profiles set up different parts of a flight. On the runway the engines idle with the canopy open. In the air the canopy is closed and the landing gear is already retracted.',
'Take the airborne start. Line up a mountain pass in the head-up display, then switch outside to check your heading against the landscape.',
'eagle:Valley crossing|eagle-seat:Head-up display|eagle-ground:Runway profile'),
('f16','Air','F-16C Falcon','Single-engine fighter',
'The Falcon puts two configurable displays below the head-up display. You can change what each screen shows without taking your hands off a mapped controller.',
'The simulated airframe includes retractable gear, a moving canopy, speed brakes and incremental flap settings. The cockpit has separate camera settings for desktop and headset use. Weapons are disabled.',
'With the default bindings and Num Lock on, use keypad 1 and 3 to cycle display pages. Keypad 2 swaps the two screens.',
'falcon:Airborne|falcon-seat:Flight displays|falcon-ground:On the ground'),
('p38','Air','P-38 Lightning','Twin-engine fighter',
'Two engine nacelles extend into long tail booms. The pilot sits between them in a narrow central pod with a clear view over the nose.',
'Look left across the wing to see how close the engine sits to the cockpit. Compare that view with the paired engine instruments on the panel. The aircraft comes with 18 paint schemes.',
'Choose World War II / P-38 Lightning in Setup. Start in flight over Utah, hold the ridge on the horizon and compare the left and right gauges as you change power.',
'lightning:Banking over Utah|lightning-booms:Twin booms from above|p38:VehicleEditor studio|p38-seat:Over Utah|p38-panel:Instrument panel|p38-wing:View across the wing'),
('p51','Air','P-51D Mustang','Propeller aircraft',
'The Mustang pairs a piston engine with a constant-speed propeller. The governor changes blade pitch as the engine load changes.',
'The propeller lever commands between 1,600 and 3,000 engine RPM. At low power the governor can reach its pitch limit, letting engine speed drop below the selected value.',
'Start in level flight. Set a propeller speed and ease back on the throttle. Watch the tachometer for the point where the governor runs out of adjustment.',
'mustang:Over Utah|mustang-seat:Instrument panel|mustang-ground:Tailwheel stance|flyby:Underside'),
('ah64','Air','AH-64 Apache','By request only · Preview',
'The Apache has a tandem cockpit. The rear position sits higher, giving the pilot a view over the forward station.',
'Compare the windscreen framing and the instrument panels from the two seats. The external view comes from VehicleEditor.',
'Preview only. The AH-64 is held pending license confirmation and is unavailable in the public installer.',
'apache-seat0:First cockpit view|apache-seat1:Second cockpit view|apache-profile:VehicleEditor profile'),
('r44','Air','Robinson R44','Light helicopter',
'The R44 replaces a runway takeoff with a balance of collective, cyclic and pedal inputs. Its open forward view makes small movements against the pavement easy to spot.',
'The runway start gives you a cold helicopter. An airborne Salt Lake City entry applies hover trim once. From there, keeping the aircraft over a fixed point is up to you.',
'Pick a mark on the ground, raise collective gently and use small cyclic corrections to keep the mark in the same part of the windshield.',
'robinson:Runway stance|robinson-seat:Pilot seat|robinson-front:Rotor and skids'),
('sidewinder','Air','AIM-9 Sidewinder','Aircraft store',
'The Sidewinder is an infrared-guided store carried by the F-14B, F-15D and F-16. The simulation uses engine heat as a simplified target signal.',
'Look for the slim bodies at the wingtips of the F-16. The Vehicle Editor lets you inspect their placement on the aircraft.',
'Install one of the three fighters. Content Manager includes the aircraft stores automatically. Choose the corresponding range scenario to see the loaded jet.',
'sidewinder:F-16 wingtip stores|store-pair:Stores separating from the Tomcat'),
('sparrow','Air','AIM-7 Sparrow','Aircraft store',
'The Sparrow is a radar-guided store carried by the F-14B and F-15D. It relies on the carrying aircraft for radar support in the simulator.',
'Compare the longer body and prominent fins with the Sidewinder in the same view. Both models were created for Sim2027.',
'Select the F-14B or F-15D in Content Manager. The shared stores install automatically. Choose F14BRange or F15DRange in the launcher.',
'sparrow:Tomcat from below|store-pair:Separation in the F-14B range'),
('vesper','Ground','Vesper GT','Rear-wheel-drive coupe',
'The Vesper GT is a sapphire-blue coupe with a low roofline, a sculpted nose and a long rear hatch. From the driver\'s seat, the blue fenders frame the road ahead.',
'The front wheels steer and the wider rear tires put power down through a five-speed gearbox. Compare the view over the hood with the chase camera to see how closely the rear wheels follow the inside of a bend.',
'In Content Manager, choose Cars and Trucks / Vesper GT (38.4 MiB). Start Free exploration on Earth, select Vesper GT and choose the Alpine Loop in Utah. Earth Starter supplies the roads.',
'vesper-front:On the Alpine Loop|vesper-seat:Driver view in Little Cottonwood Canyon|vesper-chase:Little Cottonwood from behind'),
('corvette','Ground','Corvette C6','Sports car · Preview',
'The Corvette is a preview only and is unavailable for download. On Utah’s Alpine Loop, the Corvette’s long hood frames a narrow ribbon of pavement. Look through the bend toward the next stand of trees to judge how early to turn.',
'Start the engine in neutral and listen for the idle to settle near 900 RPM. The wheel drive responds to gear selection and throttle, and the car slows under engine braking when you lift off in gear.',
'Hold S to start, select first with 1 and accelerate with A. Follow a painted line from the driver’s seat before checking the car’s position from outside.',
'car:Alpine Loop|driver:Driver on SR 92|corvette:Little Cottonwood|crater-road:Haleakalā'),
('bavaria','Ground','Bavaria Sport','Sports saloon',
'The Bavaria puts driver setup at the center of a road test. Adjust the steering column, set the mirrors and tune the dashboard lighting before pulling away.',
'Steering supports a mapped wheel as well as button inputs. Separate accelerator and brake bindings let you use driving pedals alongside your flight controls.',
'Select the driver’s seat with F1. Pan the rear mirror with the bracket keys, then hold Ctrl to adjust the left mirror.',
'bavaria:Center Street, Provo|bavaria-seat:I-15 underpass|bavaria-side:Hanalei approach'),
('armored','Ground','Armored Car','Diesel vehicle',
'The diesel armored car trades the open view of a sports car for narrow windows. Judging the position of the front wheels becomes part of the drive.',
'Power reaches the wheels through a limited-slip transmission. Compare the response under power and on overrun with the electric planetary variant.',
'Start in American Fork Canyon. Follow the white edge line through a bend, then use the exterior camera to check the clearance between the tires and the shoulder.',
'diesel:American Fork Canyon|diesel-seat:Big Cottonwood|diesel-front:Waimea Canyon'),
('ev','Ground','Armored Car EV','Planetary rover',
'The electric variant is included with Armored Car. The Moon and Mars locations shown here are previews. The same controls feel different as gravity changes the available grip.',
'The fuel gauge now reads battery charge. The motor can be ready at zero RPM, and lifting off returns energy to the battery when the pack has room.',
'On the Moon, brake before turning. Try the same bend at a crawl to see how much traction is available for steering.',
'ev:Jezero drive|ev-seat:Driver on Mars|ev-lunar:Copernicus rim'),
('kestrel','Ground','Kestrel 6×6','Open survey rover',
'The Kestrel carries a survey display and forward and rear mast cameras across lunar troughs and Martian channels.',
'Six independently sprung wheels share a 300 kW electric drive and a 360 kWh battery. In normal and crawl modes the rear axle steers opposite the front. Crab steering turns all six wheels in parallel.',
'Choose Cars and Trucks / Kestrel in Setup and start Free exploration on Earth. Select Mars with Kestrel for Jezero. For Copernicus select Moon, Kestrel and Armored Car + EV together. Stop above a slope. Check the grade on the survey display, then use Ctrl+I in Normal view to compare the driver and mast sightlines.',
'kestrel:Lunar rille|kestrel-seat:Survey display|kestrel-mars:Martian channel'),
('scout','Ground','Kestrel Scout 6×6','Open electric rover',
'Drive Scout straight onto the Utah scrubland or across the dunes of Titan. Its open driving position gives you a clear view of the ground just ahead of the front wheels.',
'The six-wheel Scout uses a 90 kW electric motor and a 98 kWh battery. Choose Cars and Trucks / Kestrel Scout 6x6 in Content Manager 2. It runs independently of Raceta and the larger Kestrel.',
'Open Run-Scout-Solo.cmd in scripts/launch to start in Utah. Add Solar System / Surfaces for Run-Scout-Solo-Titan.cmd. Compare how the suspension settles after crossing a ridge in each environment.',
'scout-solo:Utah scrubland|scout-solo-seat:Driving position|scout-solo-titan:Titan dunes|scout-solo-rear:Rear deck'),
('truman','Sea','USS Harry S. Truman','Aircraft carrier · Deck operations',
'Approach the carrier from astern off Oʻahu. The angled landing area, island and open hangar make the ship a moving airfield.',
'The hull samples the water across a grid of buoyancy points. Waves lift the bow and stern at different times, and a change of heading alters how the carrier rolls in the swell.',
'Choose the standard Truman scenario with Hawaii and the F-14B installed. Watch the wake and deck edge against the horizon as the ship moves.',
'ship:Under way|deck:Landing area|island:Carrier island|hangar:Hangar deck'),
('truman-bridge','Sea','Truman Bridge','Aircraft carrier · Truman',
'Move from the flight deck to the helm. This carrier configuration opens up the bridge for both desktop and headset users.',
'Look through the forward windows past the instruments to the deck. The night view makes the contrast between illuminated controls and the dark sea particularly clear.',
'Choose MauiCarrier with Hawaii, Truman and the F-14B installed. Compare the heading readout with the line of the deck and the horizon outside.',
'helm:Helm station|rain:Forward windows|night-watch:Night watch|island:Bridge exterior'),
('scout-carrier','Space','Raceta Scout Expedition','Spacecraft with rover pod',
'This Raceta configuration trades the standard freight module for a detachable Scout pod. Its lift carries the rover from the bay to the ground.',
'For the Earth exercise, select Raceta + Scout rover and cargo pods in Setup. Add Surfaces for Titan. The carrier retains the standard flight controls while the CARGO panel manages the lift and rover.',
'Launch Run-Scout-Earth.cmd. Leave 15 metres clear to port, open CARGO with Ctrl+Shift+9 and choose DEPLOY. Once the ramp opens, select ROLL OUT.',
'scout-deck:Inside the carrier bay|scout-rollout:Deploying Scout|scout-parked:Detached pods|scout-freight:Freight exchange'),
('raceta','Space','Raceta','Hover and orbital spacecraft',
'Raceta can lift vertically, translate sideways and transition to forward flight. The Scout Expedition configuration carries a six-wheel rover in a detachable pod.',
'Assisted flight levels the craft when the stick returns to center. Stop and hover first commands braking above 40 m/s. The automatic approach slows the vehicle before beginning its descent.',
'Start Run-Cargo-Exchange.cmd. Open CARGO with Ctrl+Shift+9, release the freight pod and confirm within five seconds. Wait for POD RELEASED before lifting clear. Target the Scout pod for pickup.',
'raceta:Hover departure|raceta-seat:Flight deck|raceta-ground:Aft view|scout-freight:Freight exchange|scout-parked:Scout and freight pods')]
gallery=[
('canyon-snow','Roads','Snow on the canyon road','Snow collects on the shoulders and between the wheel tracks. Advance one frame to compare the dry road from the same position.'),
('canyon-dry','Roads','The same bend in dry weather','The exposed pavement and clear shoulders make the lane edges easier to pick out.'),

('ch-aletsch','Switzerland','Aletsch Glacier','Follow the dark bands of debris down the ice between the peaks of the Bernese Alps. Start at aletsch.'),
('ch-kloten','Switzerland','Crossing runways at Kloten','Look northwest across the terminals and taxiways of Z\u00fcrich Airport. Start at zurichfield.'),
('ch-eiger','Switzerland','North face of the Eiger','The last patches of snow trace ledges above the green slopes of the valley. Start at eiger.'),
('tomcat-range','Flight','Tomcat on the range','A brief flash below the cockpit marks a cannon burst over Great Salt Lake in F14BRange.'),
('lightning-range','Flight','Between the propellers','The P-38 fires from the nose during LightningRange. The machine guns and cannon have separate ammunition counters.'),
('scout-solo-titan','Space','Six wheels on Titan','Kestrel Scout on the equatorial dunes. The solo start puts you in the rover at ground level.'),
('scout-rollout','Space','Scout rolls out','The lift lowers Scout beneath Raceta. The six-wheel rover rolls down the ramp to port.'),
('lightning','Flight','Silver over Salt Lake','Sunlight runs along the polished wing and engine nacelles as the P-38 Lightning banks over the valley.'),
('oahu-sunbreak','Atmosphere','A break over O\u02bbahu','The sun peeks through a gap in the clouds, lighting their edges above the island.'),
('lake-ember','Atmosphere','An orange horizon','A narrow band of orange separates the clouds from their reflection on Great Salt Lake.'),
('vesper-front','Roads','Vesper GT on the Alpine Loop','The Vesper GT on SR 92 in Utah. Follow the bends from the low driver seat or switch to the chase camera.'),
('car','Roads','Through the Alpine Loop','The Corvette follows SR 92 toward Sundance. Watch the double yellow line turn away between the pines.'),
('fog-top','Atmosphere','Above the fog bank','At 620 m above Center Street in Provo, fog conceals the valley floor while the Wasatch peaks stand in clear air.'),
('interchange','Roads','I-15 meets I-215','From above eastbound I-215, trace each loop to its merge. The two freeways cross at different heights.'),
('canyon-fog','Atmosphere','Into the fog on SR 210','On Little Cottonwood Canyon Road, the trees vanish before the nearest stretch of guardrail. The low fog preset sets visibility to 450 m.'),
('pali-highway','Roads','Pali Highway','Tree shadows cross the Corvette’s path on the way into the Koʻolau Range on Oʻahu.'),
('underpass','Roads','Below the overpass','Follow the Bavaria south on I-15. The upper roadway has its own surface above the through lanes.'),
('bend-air','Roads','A canyon from above','From 45 m above Little Cottonwood Canyon Road, the guardrails pick out the bend between the valley walls.'),
('haze','Atmosphere','Haze over Provo','Look straight down Center Street. Near buildings retain their edges while the ridgeline fades into a deep layer of haze.'),
('hana-road','Roads','Road to Hāna','From 310 m up, follow the turns of the Hāna Highway across Maui’s green slopes.'),
('inversion','Atmosphere','Trapped in the basin','The inversion preset pools a brown layer over Provo. Compare the color and contrast of the distant mountains with the clear view.'),
('diesel','Roads','American Fork Canyon','The armored car climbs SR 92. From this angle the centerline and narrow shoulder show how much of the lane it occupies.'),
('low-fog','Atmosphere','Just above the layer','From 110 m above Provo, the mountain skyline clears the fog while the street grid disappears below.'),
('honolulu-road','Roads','Eastbound on H-1','Elevated ramps gather the surface streets of Honolulu into the freeway corridor.'),
('provo-air','Roads','Center Street to the Wasatch','The eastbound road divides the foreground and carries the eye toward the mountain front beyond Provo.'),
('cloud-shafts','Atmosphere','Sunlight through broken cloud','Gaps in the cloud deck let shafts of light through the air over the valley.'),
('bavaria-side','Roads','The Hanalei approach','A warning sign marks the next curve as the Bavaria approaches Hanalei on Kauaʻi.'),
('urban-glow','Atmosphere','City glow','Light from the street grid spreads through the air above Salt Lake Valley.'),
('waikiki-coast','Roads','Along Kalākaua Avenue','The buildings along Waikīkī frame a narrow strip of streets between the shore and the city. Diamond Head lies ahead.'),
('stratosphere','Atmosphere','Above the weather','Clouds break into small islands of white against a much larger sweep of terrain.'),
('crater-road','Roads','Haleakalā Crater Road','The tree cover gives way to open slopes on the climb toward the summit on Maui.'),
('fog-seat','Atmosphere','A driver’s view of low fog','The same low fog seen from the air surrounds the Bavaria on Center Street. Look for the last visible stretch of the yellow line.'),
('clouds','Atmosphere','Through a break in the clouds','A gap in the cloud layer reveals the valley floor far below.'),
('plumes','Space','Plumes of Enceladus','Jets of ice rise against the dark sky with Saturn on the horizon.'),
('ship','Water','Wake off Oʻahu','Sunlight catches the disturbed water behind the Truman.'),
('flyby','Flight','A pass overhead','The Mustang crosses the sunlit sky above the mountains.'),
('valley','Atmosphere','Salt Lake after dark','Lit windows rise above the streetlights of downtown Salt Lake City.'),
('kestrel-mars','Space','Into the channel','Shadows trace the six wheels of the Kestrel on the channel floor.'),
('oahu','Water','Reef runway','The runway at Honolulu stretches away from the shoreline.'),
('cloud-day','Atmosphere','Under the cloud base','Cloud shadows interrupt the bright ground beyond the runway.'),
('ice','Space','Europa in relief','Ridges and fractures catch light along the icy surface.'),
('catapult','Flight','Sunset on Catapult 1','An F-14B Tomcat holds at full afterburner aboard USS Harry S. Truman as the last sunlight catches the swells off Oahu.'),
('sweep','Flight','Wings swept back','The Tomcat’s planform stands out against city blocks.'),
('hangar','Water','Below the flight deck','Daylight enters the hangar through the openings along the hull.'),
('scout-freight','Space','Changing cargo','Raceta lifts clear of its freight pod during the cargo exchange exercise in Utah.'),
('venus-ovda','Space','Beneath the clouds of Venus','Amber haze softens the ridges of Ovda Regio. The Venus surveys package combines radar imagery with reconstructed relief.'),
('titan','Space','Amber horizon','The haze over Titan softens the outlines of the distant hills.'),
('oahu-horizon','Atmosphere','Pacific afterglow','A last sliver of sunlight shines through the clouds beyond the dark coastline of O\u02bbahu.'),
('dusk','Atmosphere','Last light','The underside of the clouds warms as the runway falls into shadow.'),
('falcon-seat','Flight','Over the ridge','The flight display sits between the pilot and the approaching mountains.'),
('earth','Space','The whole Earth','Clouds sweep across sunlit Africa as city lights trace India after dark. The Moon hangs to the right.')]
def image(key,alt):
    assert (root/'views'/(key+'.webp')).is_file()
    return f'<img loading="lazy" src="views/{key}.webp" alt="{escape(alt)}">'
def picture(key,name,caption,group=''):
    return f'<button class="picture" data-group="{group}" data-caption="{escape(caption)}">{image(key,name)}<span>{name}</span></button>'
def filters(groups):
    return '<div class="filters" aria-label="Filter by subject">'+''.join(f'<button aria-pressed="{str(g=="All").lower()}">{g}</button>' for g in ['All']+groups)+'</div>'
def page(file,title,content,active):
    links=[('index.html','Overview'),('index.html#fleet','Vehicles'),('worlds.html','Worlds'),('gallery.html','Gallery'),('tour.html','Tour')]
    nav=''.join(f'<a href="{link}"'+(' aria-current="page"' if label==active else '')+f'>{label}</a>' for link,label in links)
    html=f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>{title} · Sim2027</title><link rel="stylesheet" href="site.css"><script defer src="site.js"></script></head>
<body><header><a class="brand" href="index.html"><svg aria-hidden="true" viewBox="0 0 50 30"><path d="M0 5 49 0 19 30l4-14L42 4 19 13Z"/></svg>Sim<b>2027</b></a>
<nav>{nav}</nav><a class="download" href="https://github.com/signific999/Sim2027-Content/releases/download/rc9-001/Sim2027-Setup.exe">Download Sim2027 ↓</a></header>
<main>{content}</main>
<footer><div><strong>Sim2027 · Windows x64</strong><br>Earth Starter includes Utah and the Trainer. Choose vehicles, scenery and tools during setup.</div>
<div><a href="{repo}">Source code ↗</a> · <a href="{repo}/blob/main/FLIGHTGEAR.md">FlightGear credits ↗</a> · <a href="{repo}/blob/main/THIRD_PARTY.md">Notices ↗</a></div></footer>
<dialog aria-label="Screenshot viewer"><button id="close" aria-label="Close viewer">×</button><img alt=""><div class="tools"><button id="prev" aria-label="Previous image">←</button><div aria-live="polite"><strong></strong><p></p></div><button id="next" aria-label="Next image">→</button></div></dialog>
</body></html>"""
    (root/file).write_text(html,encoding='utf8')
cards=''
ranges={'f14b':'F14BRange','f15d':'F15DRange','f16':'F16Range','p51':'MustangRange','p38':'LightningRange'}
for i,(slug,group,name,kind,lead,detail,exercise,views) in enumerate(fleet):
    shots=[pair.split(':') for pair in views.split('|')]
    cards+=f'<a class="card" data-group="{group}" href="{slug}.html">{image(shots[0][0],name)}<div><small>{kind}</small><h3>{name} ↗</h3></div></a>\n'
    if slug in ranges:
        exercise+=f' This release includes a practice range with this aircraft. Choose {ranges[slug]} in the launcher or run <code>Run-Sim2027.cmd --scenario {ranges[slug]}.xml</code>.'
    if slug in ('f14b','p38'):
        shots.append(('tomcat-range' if slug=='f14b' else 'lightning-range','Practice over Great Salt Lake'))
    photos=''.join(picture(key,label,name) for key,label in shots)
    after=fleet[(i+1)%len(fleet)]
    page(slug+'.html',name,f"""
    <div class="wrap"><div class="trail"><a href="index.html#fleet">← All vehicles</a><a href="{after[0]}.html">Next · {after[2]} →</a></div>
    <div class="vehicle"><article><small>{kind}</small><h1>{name}</h1><p class="intro">{lead}</p><p>{detail}</p>
    <aside><small>{'Availability' if slug=='ah64' else 'Try it in the simulator'}</small><p>{exercise}</p></aside>{'<a class="textlink" href="gallery.html#roads">Explore the road network →</a>' if slug in ('corvette','bavaria','armored','vesper') else ''}</article>
    <div class="shots">{photos}</div></div></div>""",'Vehicles')
page('index.html','Overview',f"""
<div class="hero"><div><small>Desktop &amp; OpenXR · Windows</small><h1>Sim<span>2027</span></h1>
<p>Bank over Utah in the P-38 Lightning, take the helm off Oʻahu or land on the Moon. Explore Sim2027 from pavement level to orbit.</p>
<div class="buttons"><a class="primary" href="tour.html">Start the tour →</a><a class="secondary" href="#fleet">Explore vehicles</a></div></div></div>
<div class="wrap">
<div class="overview-links"><a href="#rc9">New in RC9</a><a href="#switzerland">Switzerland</a><a href="#technology">Technical overview</a><a href="#hardware">Hardware requirements</a><a href="#content">Installation</a></div>
<section id="rc9"><small>New in RC9</small><h2>From canyon roads to changing skies</h2>
<div class="features">
<article>{image('vesper-front','Sapphire-blue Vesper GT on the Alpine Loop')}<h3>Drive the Vesper GT</h3><p>Take the five-speed coupe through Little Cottonwood Canyon. Switch between the driver and chase views to judge the next bend.</p><a class="textlink" href="vesper.html">See the Vesper GT &rarr;</a></article>
<article>{image('store-pair','Two stores separate from an F-14B')}<h3>Aircraft and pilot scenarios</h3><p>Inspect the <a href="sidewinder.html">Sidewinder</a> and <a href="sparrow.html">Sparrow</a> on a loaded Tomcat. For formation practice, install the P-51 and open ExpertPilot.</p><a class="textlink" href="{repo}/blob/main/manuals/developer/ExpertPilot.md">Fly with a second Mustang &rarr;</a></article>
<article>{image('canyon-snow','Snow on a Utah canyon road')}<h3>Weather and pavement</h3><p>Try WasatchWeather with the F-15D. In WorldEditor, compare a wet departure with a snowy arrival. Natural temperature uses a historical climate atlas. New tire sounds reflect water, snow and slush.</p><a class="textlink" href="{repo}/blob/main/manuals/user/Airport-Surfaces.md">Set airport conditions &rarr;</a></article>
</div><p>Open Controls in the launcher to see actions available for your selected vehicle. <a class="textlink" href="{repo}/blob/main/manuals/user/InputMappings.md">Configure controls &rarr;</a></p></section>
<section id="switzerland"><small>RC8 &middot; Optional scenery</small><h2>Z&uuml;rich and the Swiss Alps</h2>
<div class="features">
<article>{picture('ch-kloten','Zurich Airport','The crossing runways at Kloten.')}<h3>Depart from Kloten</h3><p>Start on runway 16 at <code>lszh</code> or fly the approach from <code>kloten</code>. Eight layers of aerial photography cover Switzerland, reaching about 80 cm per pixel at the airport.</p></article>
<article>{picture('ch-eiger','North face of the Eiger','The valley below the north face.')}<h3>Follow the valleys</h3><p>Trace the river through Interlaken between Lake Thun and Lake Brienz. Turn toward the Eiger or switch to a car for the tight bends of the old Tremola road. Five local packs add roads and more than 94,000 buildings.</p></article>
<article>{picture('ch-aletsch','Aletsch Glacier','Ice and cloud in the Bernese Alps.')}<h3>Climb above the ice</h3><p>Choose <code>aletsch</code> to look down the glacier, or <code>matterhorn</code> to see the summit above Zermatt. The simulator streams terrain and imagery from disk as you travel.</p></article>
</div>
<p>In Content Manager, select <strong>Zurich and the Swiss Alps</strong> (3.28 GiB download, 5.06 GiB installed). Restart Sim2027 and select the Shared Earth renderer. For a first look, run <code>Run-Sim2027.cmd --earth-renderer shared --entry zurichfield</code>.</p>
<p>Imagery by swisstopo, with modified Copernicus Sentinel data (2023). Terrain from Copernicus WorldDEM-30. Map data &copy; OpenStreetMap contributors and HydroLAKES. <a class="textlink" href="{repo}/blob/main/manuals/user/Switzerland.md">Destinations and credits</a></p>
<a class="textlink" href="gallery.html#switzerland">Open the Swiss gallery &rarr;</a>
<h3>Five aircraft practice ranges</h3>
<p>Install the <a href="p38.html">P-38</a>, <a href="p51.html">P-51</a>, <a href="f14b.html">F-14B</a>, <a href="f15d.html">F-15D</a> or <a href="f16.html">F-16</a> to add its range scenario. Try the fixed sight against practice panels, then follow the uncrewed aircraft to review hits. <a class="textlink" href="gallery.html#flight">See the range flights &rarr;</a></p>
<h3>At ground level</h3><p>Look for broadleaf trees, ferns and new forest-floor textures. Hawaii also gains updated street lighting and revised roads on O&#699;ahu.</p></section>
<section><small>Inside the simulator</small><h2>From runway to orbit</h2>
<div class="features">
<article>{image('oahu-sunbreak','Sunlight breaks through clouds above O\u02bbahu')}<h3>Weather and light</h3><p>Fly through low fog, watch haze soften the distant peaks and climb above a valley inversion. <a class="textlink" href="gallery.html#atmosphere">Compare four skies over Provo →</a></p></article>
<article>{image('ship','Wake behind the Truman')}<h3>Moving surfaces</h3><p>Drive beneath an elevated freeway, climb a forested canyon or take the helm in a rolling swell. <a class="textlink" href="gallery.html#roads">Explore the road network →</a></p></article>
<article>{image('plumes','Saturn above Enceladus')}<h3>Other worlds</h3><p>Drive a rover through the lunar highlands, survey a channel on Mars or look back at Saturn from Enceladus. Gravity changes the way you brake, steer and hover.</p></article>
</div><a class="textlink" href="gallery.html">Browse the screenshot gallery →</a></section>
<section class="atlas-link"><div><small>World guide</small><h2>Planets and moons</h2>
<p>Trace the ice on Europa, look down into Jezero crater and fly above the cloud belts of Jupiter. Compare distant and close views of every destination.</p>
<a class="textlink" href="worlds.html">Explore all {sum(len(group) for _,group in systems)} worlds →</a></div>
<a href="worlds.html#io">{image('io-high','Io from orbit')}</a><a href="worlds.html#io">{image('io-low','The plume at Pele on Io')}</a></section>
<section id="fleet"><small>Vehicle guide</small><h2>Choose your vehicle</h2>
<p>Choose a vehicle to see its controls, capabilities and camera views. The AH-64 and Corvette are previews only.</p>
{filters(['Air','Ground','Sea','Space'])}<div class="grid">{cards}</div></section>
<section id="technology"><small>Technical overview</small><h2>How the simulation works</h2>
<div class="systems">
<article><h3>Flight performance</h3><p>FlightLab lets you compare simulated aircraft performance with measured data. At 19,800 ft in a standard atmosphere, the clean P-38 reached 401.3 mph true airspeed in the calibration run. The 1944 flight test recorded 402.5 mph at the same power setting.</p><a href="{repo}/blob/main/manuals/user/FlightLab.md">See the P-38 tests</a></article>
<article><h3>Grip and braking</h3><p>Braking and cornering draw on the same tire grip. Vehicle Lab reports each wheel's brake command and how much of its available grip it uses. Export a test to CSV to compare lateral acceleration and path error as the tires break away.</p><a href="{repo}/blob/main/manuals/user/VehicleLab.md">Explore vehicle tests</a></article>
<article><h3>Wind, water and deck motion</h3><p>Set the surface wind in knots and the direction it blows from. Change the swell direction independently to put waves on Truman's beam or bow. On final approach in the F-14B, watch the landing area move against the horizon.</p><a href="{repo}/blob/main/manuals/user/Water.md">Try a beam sea</a></article>
<article><h3>Atmosphere and visibility</h3><p>Regional haze reduces contrast over distance. Local fog can obscure a valley floor while the ridges stay clear. Volumetric lighting shows how sunlight scatters through the air as you climb out of the layer.</p><a href="{repo}/blob/main/manuals/user/Weather.md">Set up Utah valley fog</a></article>
<article><h3>Planetary terrain</h3><p>Explore surface relief from orbit and then inspect it at rover height. The world guide identifies simulated terrain and distinguishes solid surfaces from the giant planets, where the close views show cloud tops and there is no landing surface.</p><a href="worlds.html">Compare altitude views</a></article>
<article><h3>Recording and replay</h3><p>Press <kbd>Ctrl+Shift+F1</kbd> to record every unit in a scene, including parked vehicles. The recorder follows completed simulation updates. Replay a carrier recovery from another camera with the same scenario and assets installed.</p><a href="{repo}/blob/main/manuals/user/Recording-and-Playback.md">Review a flight</a></article>
</div></section>
<section id="hardware"><small>Before you install</small><h2>Hardware requirements</h2>
<div class="hardware-grid">
<div><h3>Desktop</h3><p>Use 64-bit Windows and a GPU with a Direct3D 12 driver supporting Shader Model 6.0. Allow <strong>42 GiB free</strong> for a full install, plus space for upgrade backups. Select fewer regions and vehicles to save space.</p>
<h3>Optional VR</h3><p>Connect a compatible headset and activate its OpenXR runtime. Press <kbd>Ctrl+Tab</kbd> to switch between desktop and VR during a session. If the headset uses a different GPU, launch with <code>--vr</code>.</p>
<h3>Tested PC</h3><p>Intel Core i9, 64 GB RAM and GeForce RTX 4090. Minimum CPU and memory requirements have yet to be benchmarked.</p></div>
<div class="presets"><h3>Which preset will I get?</h3>
<p>Content Manager chooses the highest row where your PC meets all three thresholds on first install. These are starting settings and carry no frame rate guarantee.</p>
<table><caption>Memory in MiB. VRAM is dedicated graphics memory.</caption>
<thead><tr><th scope="col">Preset</th><th scope="col">CPU<br>threads</th><th scope="col">RAM</th><th scope="col">VRAM</th></tr></thead>
<tbody><tr><th scope="row">Ultra</th><td>12</td><td>31,000</td><td>12,000</td></tr>
<tr><th scope="row">High</th><td>8</td><td>15,000</td><td>8,000</td></tr>
<tr><th scope="row">Balanced</th><td>4</td><td>7,600</td><td>4,000</td></tr>
<tr><th scope="row">Low</th><td colspan="3">Below Balanced</td></tr></tbody></table>
<p>Satellite imagery depends on memory alone. For example, 8 CPU threads, 16 GiB RAM and 12 GiB VRAM start at High with Ultra imagery. Lower imagery resolution in the launcher to save VRAM.</p></div>
</div><a class="textlink" href="#content">Choose what to install &darr;</a></section>
<section id="content"><small>Content and tools</small><h2>What comes with RC9?</h2>
<p><strong>Content Manager 2</strong> adds the standalone Scout option. If you have the original manager, open it and check for updates. For a first installation, download setup and choose an installation folder. Confirm your packs and select Install / verify. Open Sim2027-Content.exe to see new packs and manage updates. Run-Sim2027.cmd checks daily. Only the manager updates automatically.</p>
<p>The installers use a self-signed certificate. Windows may show an untrusted publisher warning. <a class="textlink" href="{release}">Check the installer SHA-256 and release notes →</a></p>
<p>Choose <a href="scout.html">Kestrel Scout 6×6</a> under Cars and Trucks to drive it independently. Add Surfaces for Titan. The <a href="scout-carrier.html">Raceta Scout Expedition</a> includes the rover automatically. For Mercury, choose Mercury surveys to add regional terrain and orbital imagery.</p>
<p>Fly the <a href="p38.html">P-38 Lightning</a> or select Venus surveys for regional radar and stereo terrain. Setup adds Surfaces and Orbital Atlas automatically. Select Kestrel too for a drive at Venera 13.</p>\n<p>Select Scenery / Moon and Copernicus (4.47 GiB download, 7.94 GiB installed). Select Kestrel and Armored Car + EV with Moon for Copernicus. Select Explorer with Moon for LunarOrbit.</p>
<p>Select Scenery / Mars and Jezero (3.78 GiB download, 7.94 GiB installed). Select Kestrel with Mars to explore Meridian House in Jezero. Moon and Orbital Atlas are independent options.</p>
<p>Select Solar System / Surfaces to include the Orbital Atlas and 826 MiB of additional terrain. Explore Mercury, Venus, Io, Europa, Enceladus, Ganymede, Callisto, Mimas, Tethys, Dione and Rhea. On Titan, visit the Huygens channel, equatorial dunes and northern shore. Select Armored Car + EV with Surfaces to install the three Titan rover launch scripts.</p>
<p>RC4.3 improves the Great Salt Lake shoreline and low-gravity rover handling. Setup includes ten more manuals.</p>
<p>Select Solar System / Orbital Atlas for 16 orbital views, including the moons of Jupiter and Saturn. Open scripts/launch/Run-Solar-System.cmd, then use Page Up and Page Down to change destinations. The optional 875 MiB download includes the orbital textures.</p>
<p>Press <kbd>Ctrl+Tab</kbd> to switch between desktop and OpenXR during a session. RC4.2 also updates desktop mirroring in VR.</p>
<p>Choose <a href="kestrel.html">Kestrel 6×6 Expedition Rover</a> under Cars and Trucks for a 362 KiB download. Drive it on Earth in Free exploration.</p>
<p>RC4 adds Bavaria Sport, Armored Car with its electric variant, and Raceta. Choose Bavaria Sport, Hawaii and Truman together for the TrumanElevator scenario. Earth Starter pairs the Trainer with Utah scenery and global elevation data. Choose Marine / USS Harry S. Truman in setup and start TrumanPacific to command the carrier. Demo Vehicles groups Trainer and six optional samples. Choose F-14B, F-15D, F-16, P-38, P-51 or R44 individually. Select both F-14B and Truman for the TomcatPacific catapult start. Select Scenery / Hawaii together with Truman and the F-14B for four carrier scenarios off Oahu and Maui. FlightLab, VehicleEditor and WorldEditor are available in the tools pack.</p>
<p>Download the Windows installer and allow 42 GiB free for a full installation. Choose Install / verify, then open Run-Sim2027.cmd. Select the tools pack to run FlightLab experiments with these five aircraft.</p>
<a class="textlink" href="{release}">Read the release notes ↗</a></section></div>""",'Overview')
page('gallery.html','Gallery',f"""
<div class="wrap"><section><small>{len(gallery)} simulator captures</small><h1>Screenshot gallery</h1>
<p>Visit <a class="textlink" href="worlds.html">Planets and moons</a> for paired views. Open a frame to see the full view. Use the arrow keys to move between images and Escape to return.</p>
<div class="shortcuts"><a href="#roads">Explore the road network →</a><a href="#atmosphere">Compare visibility →</a></div>
{filters(['Switzerland','Roads','Atmosphere','Flight','Water','Space'])}
<div id="switzerland" class="road-guide" hidden><small>RC8 &middot; Swiss scenery</small><p>Source imagery by swisstopo. Contains modified Copernicus Sentinel data (2023). Map data &copy; OpenStreetMap contributors. <a class="textlink" href="index.html#switzerland">Install the region and find each view &rarr;</a></p></div>
<div id="flight" class="road-guide" hidden><small>Aircraft practice</small><p>Choose F14BRange for the Tomcat or LightningRange for the P-38. Each scenario comes with its aircraft.</p></div>
<div id="roads" class="road-guide" hidden>
<small>Utah &amp; Hawaii</small><h2>From interchange to canyon</h2>
<p>Trace the ramps from the air, then drop to the driver’s seat. On modeled two-level crossings, the tires follow the upper or lower road surface. In the canyons, watch the grade, centerline and guardrails change through each turn.</p>
<p><strong>Try the 46 km drive.</strong> In the launcher, choose Earth → Utah → Surface. Pick the SR 92 start in Lehi and follow Timpanogos Highway through American Fork Canyon, over the Alpine Loop and past Sundance to US 189.</p>
<a class="textlink" href="{repo}/blob/main/manuals/user/Airports.md">More driving routes ↗</a>
</div>
<div id="atmosphere" hidden>
<div class="comparison">
<div><small>Visibility study · Provo, Utah</small><h2>One valley, four skies</h2>
<p>Look along Center Street toward the Wasatch Range. Change the air layer while the camera and time of day stay fixed, then climb above the valley.</p>
<div class="options" role="group" aria-label="Atmospheric preset">
<button data-air="clear" aria-pressed="true">Clear</button><button data-air="haze" aria-pressed="false">Haze</button><button data-air="inversion" aria-pressed="false">Inversion</button><button data-air="fog" aria-pressed="false">Low fog</button>
</div>
<div class="options" role="group" aria-label="Height above street">
<button data-height="0" aria-pressed="true">110 m</button><button data-height="1" aria-pressed="false">620 m</button>
</div><p id="condition" aria-live="polite"></p></div>
<img id="compare" alt="Clear air above Provo" src="views/provo-air.webp" loading="lazy">
</div></div>
<div class="grid gallery">{''.join(picture(key,name,caption,group) for key,group,name,caption in gallery)}</div></section></div>""",'Gallery')


def pair(name, label, note):
    key=name.lower()
    far,near=('earth','lake-ember') if name=='Earth' else (key+'-high',key+'-low')
    caption='Closer orbit' if name in giants else 'Low altitude'
    return f"""<article class="world" id="{key}">
    <div class="world-title"><h3>{name}</h3><a href="#destinations">Destinations ↑</a></div>
    <div class="pair">{picture(far,name+' · From orbit',note)}{picture(near,name+' · '+caption+' · '+label,note)}</div>
    <p>{note}</p></article>"""

jump=''.join(f'<a href="#{name.lower()}">{name}</a>' for _,group in systems for name,_,_ in group)
rows=''.join(f'<section class="system"><small>0{i} / 0{len(systems)}</small><h2>{title}</h2>'+''.join(pair(*entry) for entry in group)+'</section>' for i,(title,group) in enumerate(systems,1))
page('worlds.html','Planets and moons',f"""
<div class="wrap atlas"><section id="destinations">
<small>World guide · {sum(len(group) for _,group in systems)} destinations</small>
<h1>Planets and moons</h1>
<p class="intro">Start in orbit and descend toward the landscape. On Jupiter, Saturn, Uranus and Neptune the second view stays in orbit above the clouds. These four worlds have no landing sites.</p>
<div class="world-jump">{jump}</div>
<p>Open either image to enlarge it. Use the arrow keys to compare views. The simulator combines survey data with illustrative relief and simulated lighting. <a class="textlink" href="{repo}/blob/main/manuals/user/OrbitalAtlas.md">Read the atlas guide →</a></p>
</section>{rows}</div>""",'Worlds')

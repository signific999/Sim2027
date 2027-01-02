"""Illustrated technical guide. Each entry links to a shipped example or implementation."""
from html import escape
from pathlib import Path

# Anchor, heading, capture, caption, overview, technical detail, exercise, reference.
topics = [
('motion','Six degrees of freedom','p38-wing','Looking along the wing of the P-38',
'An aircraft can move forward, sideways and vertically. It can also roll, pitch and yaw. A force applied away from the centre of mass can change both kinds of motion at once.',
'The solver tracks linear motion and angular momentum. The distance and direction from the centre of mass to a force determine its turning effect. Roll a wing into a bank and some of the lift now pulls the aircraft sideways. Less of it supports the weight.',
'Start the P-38 airborne. Bank gently, then hold the bank without pulling back. Watch the horizon and altimeter together.',
'src/simulation/dynamics/dynamics.cpp'),
('orbits','Orbital mechanics','earth','Earth across the day and night boundary',
'An orbit is a continuous fall. With enough sideways speed, the ground curves away as quickly as the vehicle falls toward it.',
'Raceta can climb under power, turn for insertion and coast once it reaches its orbital target. Gravity keeps acting after thrust ends. The Orbital Atlas uses a separate guided camera, so its timed journeys between moons do not model spacecraft flight.',
'Start Raceta alone, close the lock and take a flight station. With controls centred and throttle idle, press Page Up and then O during ascent. Watch the Orbit display for the change to coast.',
'manuals/vehicles/Raceta.md'),
('structure','When a wing breaks','mustang','P-51D Mustang with both wings intact',
'Losing a wing panel changes where the remaining lift acts. That imbalance can start a roll before the pilot makes any input.',
'On aircraft with panel damage, the solver combines the lift contributions of surviving sections. It shifts the centre of lift and updates induced drag for the remaining span. A detached panel can take its moving control surfaces with it.',
'Install the P-51 and choose MustangWingBreakup. Watch the left outer wing and aileron separate in the exterior view. Which way does the aircraft roll?',
'manuals/developer/Fixed-Wing-Structure.md'),
('systems','From engine to instruments','pilot','The front cockpit of the F-14B',
'Watch two needles on the same dial tell different stories. The Tomcat displays airspeed and Mach together, while the Vesper turns engine speed into road speed through a gearbox.',
'The F-14B uses separate data channels for the airspeed needle and Mach disk. On the Vesper, five forward ratios connect the engine to the rear wheels. Braking and cornering share the available tire grip. Vehicle Lab can export the response of each wheel.',
'Install Vesper GT. Compare the tachometer and speedometer before and after an upshift on a straight road.',
'manuals/user/VehicleLab.md'),
('pilots','What the second pilot knows','flyby','The Mustang seen from below',
'A second aircraft can fly an assigned course while you fly the lead. Its behaviour depends on the instructions in the scenario.',
'In ExpertPilot the second Mustang starts at 120 m/s and 3,500 m above sea level. It targets a five-degree turn to the right, a ten-metre climb and 122 m/s. It follows those targets independently, with no traffic awareness or terrain avoidance in this exercise.',
'Install the P-51, choose ExpertPilot and press Enter. Turn the lead away from the course. Does the other Mustang follow?',
'manuals/developer/ExpertPilot.md'),
('streaming','From orbit to the ground','stratosphere','Looking through broken clouds over Earth',
'A distant mountain range needs a broad outline. On approach, the runway and surrounding streets need fine detail. The Shared renderer changes which data it keeps close at hand.',
'The scheduler considers altitude, magnification, recent motion and available graphics memory. After three samples descending faster than 2 m/s it can forecast a lower altitude for loading detail. It limits background work and retains coarser coverage while finer pages arrive.',
'Install Zurich and the Swiss Alps. Compare the airport panorama at zurichfield with the approach at kloten. Inspect the same runway at both distances.',
'manuals/developer/EarthShared.md'),
('geography','Building a digital Earth','ch-kloten','The crossing runways at Zurich Airport',
'An aerial photograph can show a runway, but a wheel needs a surface to touch. Sim2027 combines photographs, elevation surveys and mapped geometry.',
'Swiss photography ranges from roughly 26 metres per pixel across the country to 0.8 metres at the airport. Separate elevation, road grading and pavement data shape the ground. Five regional packs supply buildings and roads. Many building heights are estimates.',
'Use the Swiss pack and start at zurichfield. Look for the crossing runways, then choose lszh for a pavement-level comparison.',
'manuals/user/Switzerland.md'),
('rendering','How a frame gets its light','valley','Individual windows in downtown Salt Lake City',
'At night, a lamp lights nearby objects and can also appear as a bright point through the camera. The renderer handles those two effects separately.',
'Direct3D 12 shaders draw surfaces and evaluate lighting. A depth check can hide glare when a light passes behind an object. Bloom spreads bright pixels into their surroundings, and tone mapping fits the resulting range of brightness onto a display.',
'Start in Salt Lake City at night. Move the camera until a building blocks a distant light, then ease back until it reappears.',
'manuals/developer/Rendering.md'),
('weather','Weather from sky to pavement','canyon-snow','Snow between the tire tracks in Utah',
'A valley can disappear into fog while nearby peaks stay in sunlight. On the ground, snow, water and ice change how the same road looks and feels.',
'Natural temperature starts from historical monthly climate data. Dynamic weather and automatic ground conditions allow surfaces to accumulate snow, melt, dry or freeze. WorldEditor can override individual airport surfaces for repeatable comparisons.',
'Install the F-15D and try WasatchTemperature. With the tools pack, compare a wet departure and snowy arrival in WorldEditor.',
'manuals/user/Airport-Surfaces.md'),
('population','Procedural landscapes','hana-road','A winding road through the green slopes of Maui',
'The simulator can fill a landscape with small objects without storing a hand-placed model for every leaf or stone.',
'GPU work places nearby vegetation and ground detail using surface information. Large plants remain visible farther away than fallen leaves. Detail settings change those distances. On rocky worlds, illustrative boulder fields add local texture to the surveyed relief.',
'Install Hawaii. Stop along the Hana road and compare nearby vegetation with the distant slopes at two Earth detail settings.',
'manuals/developer/CloseVegetation.md'),
('sky','Celestial motion','saturn-high','Saturn and its rings in the Orbital Atlas',
'A moon changes position against its parent planet as the clock advances. Moving the camera gives a different view of that relationship.',
'Sim2027 combines Astronomy Engine calculations with stored satellite tracks. The Orbital Atlas groups moons with their parent planet. You can move time forward or backward, or override the lighting angle separately to inspect surface features.',
'Open the Orbital Atlas at Jupiter. Use Page Down to visit Io, then + or - to change time. Press R to restore the clock and lighting.',
'manuals/user/OrbitalAtlas.md'),
('sound','Sound in motion','falcon','F-16 in flight over Utah',
'An approaching jet sounds higher than the same jet flying away. Inside the cockpit, the engine stays beside the listener even as the landscape rushes past.',
'The audio mixer adjusts engine layers with operating state. Outside the cabin it uses source and listener velocities along the line of sight for the Doppler shift. A supersonic shock can reach a listener after the aircraft has passed.',
'Choose the F-16. Listen from the cockpit, then switch to an exterior view. Increase the throttle gradually and listen for changes in pitch and engine layers.',
'manuals/developer/Sound.md'),
('vr','Two views in virtual reality','p38-seat','Desktop view of the P-38 instrument panel',
'Lean toward an instrument in VR and the canopy frame shifts against the scenery. Each eye sees the cockpit from a slightly different position.',
'OpenXR supplies a pose and field of view for each eye. Sim2027 builds separate projections and submits the views for the predicted display time. Head movement changes the viewpoint within the cockpit while the aircraft continues its own motion.',
'With a compatible headset and active OpenXR runtime on the same GPU, open the P-38 cockpit and press Ctrl+Tab. Lean to the side, then switch back.',
'src/xr/xr.h'),
('shared-world','One world for many vehicles','scout-rollout','Kestrel Scout rolling off the Raceta lift',
'A rover can ride inside a spacecraft and then drive onto the terrain. A Tomcat pilot can land on a deck that moves beneath the aircraft.',
'Individual vehicles use their own controls and physics in a shared scene. Deck motion changes the contact surface under the landing gear. Set the swell across the beam of Truman and watch the deck move against the horizon. Wind and swell can come from different directions. The recorder tracks every unit, including parked vehicles, on the simulation clock.',
'Choose Raceta with Scout and run Run-Scout-Earth.cmd from scripts/launch. Record the deployment with Ctrl+Shift+F1. Press it again to save, then replay from a different angle.',
'manuals/user/Recording-and-Playback.md'),
('workshop','Design and test a scenario','vesper-front','Vesper GT on the Alpine Loop',
'Vehicle Editor lets you inspect a vehicle. WorldEditor sets the scene. FlightLab measures how a design performs under controlled conditions.',
'For example, a clean P-38 in a standard atmosphere reached 401.3 mph true airspeed at 19,800 ft in the FlightLab calibration run. The 1944 reference gives 402.5 mph at that setting. This comparison checks one operating point.',
'Select Editors + FlightLab and the P-38. Open its .veh file in Vehicle Editor, then follow the calibration guide to compare the aircraft at different altitudes.',
'manuals/user/FlightLab.md'),
]

labs = {
    'motion': ('Lift in a bank', 'Bank the wings, then change speed. Can you bring the upward part of lift back to the weight of the aircraft?',
               [('Bank angle', 0, 75, 5, 45), ('Airspeed', 40, 100, 1, 60)],
               'Illustrative front view. At 60 m/s the wings support the weight in level flight. Air density and lift coefficient stay fixed. The upward fraction is proportional to speed squared times the cosine of bank.'),
    'orbits': ('Shape an orbit', 'Start with a sideways launch above Earth. Reduce the speed to meet the surface or increase it to escape.',
               [('Launch altitude', 200, 3000, 100, 400), ('Share of circular speed', 70, 150, 1, 100)],
               'Ideal two-body model using Earth radius 6,371 km and surface gravity 9.80665 m/s squared from Sim2027. Ignores atmosphere, rotation and thrust after launch. Long arcs continue beyond the frame.'),
    'streaming': ('Planning a fast descent', 'Start at 3,000 m. Change the descent rate and memory budget to see how far down the renderer can plan.',
                  [('Descent rate', 0, 1500, 50, 800), ('GPU budget', 3000, 16000, 500, 8000)],
                  'Simplified vertical slice after three steady samples. This shows the descent forecast before zoom and other scheduling rules. Terrain shape is illustrative. The forecast cannot guarantee a load will finish in time.'),
}


def lab(key):
    title, prompt, inputs, note = labs[key]
    sliders = []
    for i, (name, low, high, step, value) in enumerate(inputs):
        ref = f'{key}-{i}'
        sliders.append(f"""<label for="{ref}">{name}<output for="{ref}"></output></label>
        <input id="{ref}" type="range" min="{low}" max="{high}" step="{step}" value="{value}">""")
    return f"""<form class="lab" data-lab="{key}" aria-label="{title}">
    <div class="lab-head"><small>Interactive diagram</small><button type="reset">Reset</button></div>
    <h4>{title}</h4><p>{prompt}</p>
    <svg viewBox="0 0 480 262" role="img" aria-label="{title}" aria-describedby="{key}-result"></svg>
    <div class="lab-controls">{''.join(sliders)}</div>
    <p class="reading" id="{key}-result" aria-live="polite"></p>
    <details><summary>Model assumptions</summary><p>{note}</p></details></form>"""


def technology(repo, picture):
    base = Path(__file__).resolve().parents[1]
    jump = ''.join(f'<a href="#{key}"><b>{i:02}</b>{escape(title)}</a>'
                   for i,(key,title,*_) in enumerate(topics,1))
    related = {
        'systems': ('F-14B instruments', 'developer/F14-Instruments'),
        'weather': ('Fog and visibility', 'user/Weather'),
        'shared-world': ('Wind and swell', 'user/Water'),
        'workshop': ('WorldEditor guide', 'user/WorldEditor'),
    }
    bodies = []
    for i, (key, title, shot, alt, intro, detail, example, source) in enumerate(topics, 1):
        assert (base / source).is_file(), source
        link = 'Read the guide' if source.endswith('.md') else 'Inspect the code'
        more = ''
        if key in related:
            name, manual = related[key]
            assert (base / f'manuals/{manual}.md').is_file()
            more = f'<a href="{repo}/blob/main/manuals/{manual}.md">{name} &rarr;</a>'
        bodies.append(f"""<article class="topic{' experiment' if key in labs else ''}" id="{key}">
        <div class="topic-copy">{picture(shot,alt,title)}
        <h3><span>{i:02}</span>{escape(title)}</h3><p>{escape(intro)}</p>
        <details><summary>Under the hood</summary><p>{escape(detail)}</p>
        <a href="{repo}/blob/main/{source}">{link} &rarr;</a>{more}</details>
        <div class="exercise"><small>Try it yourself</small><p>{escape(example)}</p></div></div>
        {lab(key) if key in labs else ''}</article>""")
    return f"""<section id="technology"><small>Technical overview</small><h2>How the simulation works</h2>
    <p>Follow the forces on a wing, trace an orbit or see how the ground comes into focus during descent. Open <strong>Under the hood</strong> for the engineering behind each example.</p>
    <div class="tech-links"><a href="#motion">Lift in a bank</a><a href="#orbits">Orbital paths</a><a href="#streaming">Terrain streaming</a><a href="#sky">Sky and sound</a><a href="#vr">VR and tools</a></div>
    <details class="tech-index"><summary>Browse all {len(topics)} topics</summary><div>{jump}</div></details>
    <div class="topics">{''.join(bodies)}</div>
    <a class="textlink" href="#technology">Back to the technical overview &uarr;</a></section>
    <script defer src="technology.js"></script>"""

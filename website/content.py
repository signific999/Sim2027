"""Release-specific choices and the installation section on the overview."""
from html import escape
import json
from release_inventory import SNAPSHOT

data = json.loads(SNAPSHOT.read_text('utf8'))
tag = data['tag']
label = 'RC9'
# Update this acknowledgement only after reviewing the guide against the new build.
if tag != 'rc9-001':
    raise ValueError('Review the release label, highlights, storage, presets and installer rules in content.py')
space = 42
options = data['options']
groups = data['groups']
base = 'https://github.com/signific999/Sim2027-Content/releases/'
release = base + 'tag/' + tag
setup = base + 'download/' + tag + '/Sim2027-Setup.exe'
sections = [
    ('Earth scenery', ['scenery-switzerland', 'hawaii']),
    ('Aircraft and stores', ['vehicle-'+k for k in ('P38','P51','F14B','F15D','F16','R44')] + ['aircraft-stores']),
    ('Road, sea and space vehicles', ['vehicle-'+k for k in ('VesperGT','Bavaria','ArmoredCar','Kestrel','Scout','Truman','Raceta')]),
    ('Planetary scenery', ['moon','mars','orbit','solar-terrain','mercury','venus']),
    ('Editors and analysis', ['tools']),
]
presets = [
    ('Earth Starter', '', 'Open Run-Sim2027.cmd and choose Free exploration. Utah and global Earth terrain are included.'),
    ('Alpine Loop', 'vehicle-VesperGT', 'Select Vesper GT and the Alpine Loop in Utah. No additional scenery is needed.'),
    ('Swiss Alps', 'scenery-switzerland vehicle-R44', 'Restart after installation. Select Shared, then choose the R44 and the Z\u00fcrich Airport start.'),
    ('Carrier recovery', 'hawaii vehicle-F14B vehicle-Truman', 'Open scripts/launch/Replay-Truman-Recovery.cmd to watch the recorded approach off Oahu.'),
    ('Wasatch weather', 'vehicle-F15D tools', 'Choose WasatchWeather or WasatchTemperature in the launcher. Use WorldEditor to change airport surface conditions.'),
    ('Formation flight', 'vehicle-P51', 'Choose ExpertPilot to fly with a second Mustang. Press Enter to start.'),
    ('Titan rover', 'vehicle-Scout solar-terrain', 'Open scripts/launch/Run-Scout-Solo-Titan.cmd to drive Scout on Titan without Raceta.'),
    ('Moon base', 'moon vehicle-Kestrel vehicle-ArmoredCar', 'Open scripts/launch/Run-Copernicus.cmd to visit the lunar base.'),
    ('Jezero', 'mars vehicle-Kestrel', 'Open scripts/launch/Run-Jezero.cmd to explore Meridian House on Mars.'),
]


def size(n):
    if n >= 2**30:
        return f'{n/2**30:.2f} GiB'
    if n >= 2**20:
        return f'{n/2**20:.1f} MiB'
    return f'{n/1024:.0f} KiB'


def guide(repo):
    keys = [k for _, ids in sections for k in ids]
    if sorted(keys + ['runtime','core']) != sorted(options):
        raise ValueError('Review package coverage for this release')
    panels = []
    for title, ids in sections:
        rows = ''.join(f'<label><input type="checkbox" value="{k}"><span>{escape(options[k]["name"])}</span><small>{size(groups[k][0])}</small></label>' for k in ids)
        panels.append(f'<details><summary>{title}</summary>{rows}</details>')
    choices = []
    for title, ids, tip in presets:
        if not set(ids.split()) <= set(keys):
            raise ValueError(title)
        choices.append(f'<option value="{ids}" data-tip="{escape(tip)}">{escape(title)}</option>')
    initial = [sum(groups[k][i] for k in ('runtime','core')) for i in range(2)]
    embedded = json.dumps(data, separators=(',', ':')).replace('<', r'\u003c')
    return f"""<section id="content"><small>Content and tools</small><h2>What comes with {label}?</h2>
<p>Every installation includes the Windows simulator, Content Manager, global Earth terrain and Utah scenery. Choose the vehicles, regions and tools you want now. You can add the rest later.</p>
<p><a class="textlink" href="#{label.lower()}">New in {label}</a> &middot; Drive the <a href="vesper.html">Vesper GT</a>, try the new pilot scenarios or compare wet and snowy runways with the F-15D. The weather model uses historical climate data for natural temperatures.</p>
<div id="planner">
<div><h3>Plan a first installation</h3>
<p>Pick a starting activity, then adjust the packs below. This calculator only estimates space. Make your selections in Content Manager.</p>
<label for="activity">Starting activity</label><select id="activity">{''.join(choices)}<option value="custom" disabled>Custom selection</option></select>
<p id="activity-tip">{presets[0][2]}</p>
<p class="pack-note">Each row shows the download for that pack alone.</p>
{''.join(panels)}</div>
<div class="estimate"><small>Estimated first install</small>
<div aria-live="polite" aria-atomic="true">
<dl><dt>Download</dt><dd id="transfer">{size(initial[0])}</dd><dt>Installed files</dt><dd id="disk">{size(initial[1])}</dd></dl>
<div id="selected">Earth Starter and the Windows runtime are included.</div>
<p id="extras"></p></div>
<p class="pack-note">Totals count shared files once and include matching scenarios. Allow extra space for temporary files and upgrade backups. For a full installation, plan for {space} GiB free.</p>
<div class="buttons"><a class="primary" href="{setup}">Download setup</a></div>
<a class="textlink" href="{release}">Release notes and checksums &rarr;</a></div>
</div>
<script type="application/json" id="package-data">{embedded}</script>
<div class="systems">
<article><h3>Install and launch</h3><p>Run Sim2027-Setup.exe on 64-bit Windows. Choose a folder, select packs and click <strong>Install / verify</strong>. Start with <code>Run-Sim2027.cmd</code>. On first launch, review the graphics preset and open Controls to configure your devices.</p><a href="#hardware">Check hardware and VR support &rarr;</a></article>
<article><h3>Update an existing copy</h3><p>Close the simulator and editors. Open <code>Sim2027-Content.exe</code> in the install folder and click <strong>Check for updates</strong>. Review your selections and use <strong>Install / verify</strong>. Older installations without the manager can run setup in their existing folder.</p><a href="{repo}/blob/main/installer/ContentManager.md">Updates and offline installation &rarr;</a></article>
<article><h3>Choose compatible packs</h3><p>The F-14B, F-15D and F-16 include shared stores. Raceta adds Scout automatically. Mercury and Venus surveys include Surfaces, which adds Orbital Atlas. Moon and Mars are separate. Select all packs for an activity together to get its scenarios and shortcuts.</p><a href="worlds.html">Explore the world guide &rarr;</a></article>
<article><h3>Build and experiment</h3><p>The optional tools pack includes Vehicle Editor, WorldEditor and FlightLab. Install the vehicle you want to study alongside FlightLab. Source code is a separate download and does not include the scenery or vehicle packs.</p><a href="{repo}">Browse the source and build instructions &rarr;</a></article>
<article><h3>Control downloads</h3><p>With automatic checks enabled, the launch script checks for updates at most once a day after a successful check. Only the manager can update itself automatically. You approve simulator and content downloads. Unchecking a pack leaves installed files in place.</p></article>
<article><h3>Verify the installer</h3><p>Windows may warn about the self-signed certificate. Compare the SHA-256 of the downloaded setup with the value below or the release checksums. You do not need to change Windows trust settings.</p><code class="digest">{data['setup']}</code></article>
</div></section>"""

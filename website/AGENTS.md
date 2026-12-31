# Maintaining the Sim2027 website

## Deployment and HTML coverage

Before every public deployment, compare the current simulator and installer inventories with the website. Include new selectable vehicles and distinct playable variants. Apply the project's vehicle exclusions. Check both .veh and vehicle.xml definitions and use the native resolved settings for inherited variants. Keep previews clearly labeled and honor all distribution holds. Publishing screenshots does not authorize publishing the underlying asset.

- Give each vehicle a visible card on the overview, a description of what it can do and at least one genuine screenshot of that vehicle. Show how to select or start it and identify required content. Prefer exterior, cockpit and action views when available.
- Cover every planet and moon in SIM_WORLDS. Include at least one high view and one distinct low view of each, linked from the overview. Use an orbital view and a near-terrain view wherever supported. For orbital-only giants show the whole disc and a close cloud view. State the limitation and never imply a landing. Label simulated relief and use accurate locations.
- Use unretouched captures from the simulator or its editors. Check framing, lighting, seams and missing assets at full size. Keep captures for the website separate from downloadable vehicle files.
- Edit website/build.py and the guide data, regenerate docs with python website/build.py and run python website/check.py. When the local vehicles tree is available, pass its path as the first argument to check.py to detect new families and variants. Check the mobile and desktop layouts, cards, image viewer, links, install instructions and release URLs. Commit the generator, guide data, checks, generated HTML and images together.
- After deploying, verify the intended commit in Pages and open the public overview, vehicle and world pages and new images anonymously. Distinguish a pushed commit from a live deployment. For installer releases verify catalog hashes, clean selection and upgrade, including optional dependencies.

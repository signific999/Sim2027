const controls = document.querySelectorAll('.filters button');
const pictures = [...document.querySelectorAll('.picture')];
const viewer = document.querySelector('dialog');
const photo = viewer.querySelector('img');
let selected;
const comparison = document.querySelector('#atmosphere');
const routes = document.querySelector('#roads');
function filter(button) {
  const group = button.textContent;
  for (const option of controls) option.setAttribute('aria-pressed', String(option === button));
  for (const item of document.querySelectorAll('[data-group]')) {
    if (!item.dataset.group) continue;
    item.hidden = group !== 'All' && group !== item.dataset.group;
  }
  if (comparison) {
    document.querySelector('#switzerland').hidden = group !== 'Switzerland';
    document.querySelector('#flight').hidden = group !== 'Flight';
    routes.hidden = group !== 'Roads';
    comparison.hidden = group !== 'Atmosphere';
  }
}
for (const button of controls) {
  button.onclick = () => {
    filter(button);
    if (comparison) {
      const id = button.textContent.toLowerCase();
      history.replaceState(null, '', '#' + id);
    }
  };
}
if (comparison) {
  const layers = {
    clear: ['provo-air','clear-top','Use the street grid and mountain ridgeline as reference points.'],
    haze: ['haze','haze-top','A deep haze layer reduces contrast all the way to the mountains. The preset uses 16 km visibility.'],
    inversion: ['inversion','inversion-top','Brown air pools over the basin. At the higher viewpoint, look for the ridges emerging above it.'],
    fog: ['low-fog','fog-top','A shallow fog layer hides low ground. Its 450 m visibility setting leaves the peaks visible from above.']
  };
  let air = 'clear', height = 0;
  function update() {
    for (const button of comparison.querySelectorAll('button')) {
      const pressed = button.dataset.air ? button.dataset.air === air : Number(button.dataset.height) === height;
      button.setAttribute('aria-pressed', String(pressed));
    }
    const frame = document.querySelector('#compare');
    frame.src = 'views/' + layers[air][height] + '.webp';
    frame.alt = 'Provo from ' + (height ? 620 : 110) + ' m above Center Street, ' + air;
    document.querySelector('#condition').textContent = layers[air][2];
  }
  for (const option of comparison.querySelectorAll('button')) {
    option.onclick = () => {
      if (option.dataset.air) air = option.dataset.air;
      else height = Number(option.dataset.height);
      update();
    };
  }
  function readCategory() {
    const match = [...controls].find(button => '#' + button.textContent.toLowerCase() === location.hash);
    filter(match || controls[0]);
    if (match) document.querySelector('.filters').scrollIntoView({block:'start'});
  }
  update();
  readCategory();
  window.addEventListener('hashchange', readCategory);
}
function show(item) {
  selected = item;
  const source = item.querySelector('img');
  photo.src = source.src;
  photo.alt = source.alt;
  viewer.querySelector('strong').textContent = source.alt;
  viewer.querySelector('p').textContent = item.dataset.caption;
  if (!viewer.open) viewer.showModal();
}
function move(step) {
  const list = pictures.filter(item => !item.hidden);
  show(list[(list.indexOf(selected) + step + list.length) % list.length]);
}
for (const item of pictures) item.onclick = () => show(item);
document.querySelector('#close').onclick = () => viewer.close();
document.querySelector('#prev').onclick = () => move(-1);
document.querySelector('#next').onclick = () => move(1);
viewer.onkeydown = event => {
  if (event.key === 'ArrowLeft') move(-1);
  if (event.key === 'ArrowRight') move(1);
};
viewer.onclick = event => { if (event.target === viewer) viewer.close(); };

const planner = document.querySelector('#planner');
if (planner) {
  const {options, groups} = JSON.parse(document.querySelector('#package-data').textContent);
  const activity = planner.querySelector('#activity');
  const boxes = [...planner.querySelectorAll('input')];
  const size = bytes => (bytes / 1073741824).toFixed(2) + ' GiB';
  function updatePlan() {
    const selected = boxes.filter(box => box.checked).map(box => box.value);
    const included = new Set(['core', 'runtime', ...selected]);
    for (const id of included) {
      for (const dep of options[id].requires) included.add(dep);
    }
    const extra = [];
    for (const box of boxes) {
      box.disabled = !box.checked && included.has(box.value);
      box.indeterminate = box.disabled;
      if (box.disabled) extra.push(options[box.value].name);
    }
    let download = 0, disk = 0;
    for (const [group, bytes] of Object.entries(groups)) {
      const match = group.startsWith('auto:')
        ? group.slice(5).split(',').every(id => included.has(id))
        : included.has(group);
      if (match) {
        download += bytes[0];
        disk += bytes[1];
      }
    }
    document.querySelector('#transfer').textContent = size(download);
    document.querySelector('#disk').textContent = size(disk);
    const selection = document.querySelector('#selected');
    selection.textContent = selected.length ? 'Add these packs to Earth Starter and the runtime' : 'Earth Starter and the Windows runtime are included.';
    if (selected.length) {
      const list = document.createElement('ul');
      for (const id of selected) {
        const row = document.createElement('li');
        row.textContent = options[id].name;
        list.append(row);
      }
      selection.append(list);
    }
    document.querySelector('#extras').textContent = extra.length ? 'Content Manager also includes ' + extra.join(', ') + '.' : '';
    document.querySelector('#activity-tip').textContent = activity.selectedOptions[0].dataset.tip || 'Choose Earth Starter above to reset your selection.';
  }
  function applyActivity() {
    const ids = activity.value.split(' ');
    for (const box of boxes) box.checked = ids.includes(box.value);
    updatePlan();
  }
  activity.addEventListener('change', applyActivity);
  for (const box of boxes) box.addEventListener('change', () => {
    activity.value = 'custom';
    updatePlan();
  });
  activity.selectedIndex = 0;
  applyActivity();
}

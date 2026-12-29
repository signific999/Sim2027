const controls = document.querySelectorAll('.filters button');
const pictures = [...document.querySelectorAll('.picture')];
const viewer = document.querySelector('dialog');
const photo = viewer.querySelector('img');
let selected;
for (const button of controls) {
  button.onclick = () => {
    for (const option of controls) option.setAttribute('aria-pressed', String(option === button));
    for (const item of document.querySelectorAll('[data-group]')) {
      item.hidden = button.textContent !== 'All' && button.textContent !== item.dataset.group;
    }
  };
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

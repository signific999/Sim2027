const scenes = [
  ["Flight","Salt Lake Valley · Utah","Fly the F-14B",
    ["jet","F-14B above the valley","Look past the twin tails to the street grid below. Switch to the pilot’s seat and use the mountain ridgeline to judge your bank angle.","Enter cockpit"],
    ["pilot","Cockpit framing the valley horizon","The canopy bow frames the horizon. Compare the view ahead with the outside shot. The instrument panel hides the streets directly below the nose.","See aircraft"]],
  ["Driving","Salt Lake City · Utah","Drive the Corvette",
    ["car","Orange Corvette on airport pavement","Start on the airport apron. The painted lines and the distant mountains give you two references for the direction the car is facing.","Take the wheel"],
    ["driver","Corvette dashboard and windshield","From this low seat the pavement fills the windshield. Use the edge of the hood to line up the car before you accelerate.","Step outside"]],
  ["Carrier","USS Harry S. Truman · Hawaii","Board the Truman",
    ["deck","Carrier flight deck and wake","Follow the wake toward the stern. The landing area angles across the flight deck so an aircraft can make another pass if it misses the wires.","Visit the bridge"],
    ["helm","Helm on the carrier bridge","Look through the bridge windows above the helm. The deck stretches out to port, giving the crew a view of flight operations alongside the ship’s course.","See flight deck"]],
  ["Orbit","Earth · Orbit","Trace the night side",
    ["lights","City lights on the night side of Earth","Follow the bright chains of settlements across the dark terrain. Pull back to see how little of the planet fits into this view.","See the globe"],
    ["earth","Earth against a star field","Find the Mediterranean between Europe and Africa. The pale band around the limb shows how thin the atmosphere looks from space.","Find city lights"]],
  ["Moon","Copernicus · Moon","Visit Copernicus",
    ["moon","Lunar base on grey terrain","Follow the connecting corridors between the lunar modules. With no blue sky above the ridge, the horizon cuts straight into black space.","See lunar globe"],
    ["lunar","Near side of the Moon","The broad dark patches are ancient lava plains. Look for bright rays radiating from impact craters across the lighter highlands.","Return to base"]],
  ["Mars","Jezero Crater · Mars","Explore Jezero",
    ["mars","Connected outpost modules on Mars","Compare the rusty basin with the grey terrain at Copernicus. Use the shadows of the habitat modules to work out which direction the sunlight comes from.","View from orbit"],
    ["red","Partly sunlit Mars","Follow the curved boundary between day and night. Near that line, low sunlight casts the longest shadows across the surface.","Return to Jezero"]]
];
const get = id => document.getElementById(id);
const modal = document.querySelector("dialog");
const number = i => String(i+1).padStart(2,"0");
let current = 0, alternate = 0;
const cards = scenes.map(([name,,,first],i) => {
  const button = document.createElement("button");
  button.className = "stop";
  button.innerHTML = '<img alt="" src="views/'+first[0]+'.webp"><span><small>'+number(i)+'</small>'+name+'</span>';
  button.onclick = () => select(i);
  get("stops").append(button);
  return button;
});
function render(){
  const [,locationName,title,first,second] = scenes[current];
  const [file,alt,description,action] = alternate ? second : first;
  get("photo").src = "views/"+file+".webp";
  get("photo").alt = alt;
  get("title").textContent = title;
  get("place").textContent = locationName;
  get("detail").textContent = description;
  get("view").textContent = action;
  get("num").textContent = number(current);
  cards.forEach((c,i) => i===current ? c.setAttribute("aria-current","step") : c.removeAttribute("aria-current"));
}
function select(i){
  current = (i+scenes.length)%scenes.length;
  alternate = 0;
  render();
}
get("switch").onclick = () => {alternate ^= 1; render()};
get("next").onclick = () => select(current+1);
get("back").onclick = () => select(current-1);
get("expand").onclick = () => {
  const image = modal.querySelector("img");
  image.src = get("photo").src;
  image.alt = get("photo").alt;
  modal.showModal();
};
modal.onclick = () => modal.close();
document.addEventListener("keydown",event => {
  if(modal.open || event.altKey || event.ctrlKey || event.metaKey) return;
  if(event.key==="ArrowLeft") select(current-1);
  if(event.key==="ArrowRight") select(current+1);
});
render();

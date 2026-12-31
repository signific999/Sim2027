"""Write the launcher-compatible selection. Ship, pod and rover are independently authored."""
from pathlib import Path
folder = Path(__file__).resolve().parents[2] / 'vehicles/Raceta'
s = """<XMLObject Name="Raceta Scout Expedition" Category="Fictional" Type="Autonomous" CarrierBase="Raceta.veh">
  <Stores>
    <Items>
      <XMLStore Role="DetachableCargo" MountName="Belly" Name="Expedition"><Loader>Modules/ScoutPod.veh</Loader></XMLStore>
    </Items>
  </Stores>
</XMLObject>
"""
(folder / 'ScoutCarrier.veh').write_bytes(s.encode())

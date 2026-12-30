# Legacy vehicle XML inventory

For the current simulator start with [Native vehicle definitions](NativeVehicle.md).

Inventory of public properties in PCFS90/Loader/XMLObjects.cs. Names below are C# members. Serialization attributes can change the wire name, for example VehicleCategory is Category. This is a schema reference, not a claim of runtime support.

| Class | Properties and fields |
|---|---|
| XMLObject | Heading, Pitch, Livery, LiveryCatalog, SourcePath, Name, VehicleCategory, MeshList, StartHeightOffset, StandingEyeHeightFt, SittingEyeHeightFt, IsDecal, Pressurized, PressurizedSet, ShadowDepthBias, NearShadowDepth, FarShadowDepth, CockpitNearPass, CockpitNear, CockpitFar, CabinLighting, CabinLightingSet, CabinAmbientContrast, CabinFillIntensity, CabinFillWrap, CabinFillColor, CabinAmbientTint, CabinFillDir, Lights, Sounds, DamageEffects, FuelTanks, Stores, Splines, Type, Properties, GroundPoints, Chassis, Motor, Motors, Transmission, Aerodynamics, Hydrodynamics, Commands, Controls, StartupProfiles, Avionics, Interior, SurfaceHandler, Weapons, Extras, Colliders, MaterialsAnimated, MaterialsAlphaEmissive, Mirrors |
| XMLMirror | Name, Material, MaxViewDistance, Resolution, Reflectance, Tint, FlipNormal, Zoom, ObjectType |
| XMLColliderSettings | Nodes, Pointers, ColliderShape, ColliderType, ColliderSource |
| XMLColliderNode | FromMesh, MeshIndex, Name, Shape, UpperBound, LowerBound, Center, Radius, IdName, Type, ActivationOrientation, ActivationLength, DebounceTime, Onpress, OnpressFunc, Onon, OnonFunc, Onoff, OnoffFunc, Onchange, OnchangeFunc, InvokeOnParent, Arguments, Source, GroupName, XMLMeshLODDecalType |
| XMLMeshLOD | Primary, Filename, Liveries, ViewRange, MeshScale, ShapeCG, TrueLength, CastShadow, MakeMipMaps, ViewMinRange, DepthBias, DecalType, UserObject, Hierarchy, IgnoreList, Offset |
| XMLMeshLiveries | Default, Liveries |
| XMLMeshLiveryCatalog | Default, Items, IsEmpty |
| XMLMeshLivery | Name, Description, SourcePath, DestinationPath |
| XMLMeshIgnore | MeshIndex, Name |
| XMLMeshHierarchy | TopNode, Children, XMLMeshNodeType |
| XMLMeshNode | InternalSections, InternalMotors, InternalGuns, InternalInstruments, InternalAirfoils, Mesh, Meshes, ParentNode, OwnMeshes, LiveLowerBound, LiveUpperBound, HasLiveBounds, BoundsAreDynamic, HasCollisionMeshes, Type, Name, UpperBound, LowerBound, Sections, Motors, Guns, Instruments, Airfoils, EffectPreset, Fluid, FluidThreshold, FuelTank, Nodes |
| World3DCoord | Longitude, Latitude, Altitude |
| XMLSplineCurves | Splines |
| XMLSpline | Usage, Width, XTile, YTile, Resolution, TextureFile, Coords, Banks, ObjectSoundVolumeCurve |
| XMLObjectSound | Name, SoundFile, Looping, MuteWhenIdle, IgnoreInsulation, VolumeCurve, HighVolume, Offset, MaxAudibleDistanceMeters, IgnoreAtmosphere |
| XMLLights | LightArrays |
| XMLLightArray | Name, Intensity, Size, MeshIndex, Node, Indices, Vertices, TextureFileName, IndexList, ColorRGB, Color, ParentMesh, LightVerts, LightIndcs, SimpleVerts, VertexBuffer, IndexBuffer, PointBuffer, On, ShowGlow, Illumination, EmissiveMaterials, XMLLightIlluminationType, XMLLightIlluminationMode |
| XMLLightIllumination | Type, Mode, Interior, RangeFt, Intensity, InnerConeDeg, OuterConeDeg, Direction |
| XMLSurfaceHandler | Surfaces, Groups, BoundryNodes, WalkWallGroups, WalkWalls, WalkOpenings, WalkRadius, WalkWallThickness, CabinGravityMps2 |
| XMLWalkWallGroup | Name, Height, HeightControllerID, Closed, Points |
| XMLWalkWallPoint | MeshIndex, NodeName, VertexIndex, FaceIndex, EdgeIndex, Position |
| XMLWalkWall | A, B, X0, Z0, X1, Z1, YMin, YMax, YMinResolved, YMaxResolved |
| XMLWalkOpening | A, B, ActorPosition |
| XMLSurface | Index, ControllerID, Thickness, ActorPos, Exterior, SubmeshNodeName, NodeMesh, MeshIndex |
| XMLSurfaceGroup | ControllerID, Thickness, ActorPos, Exterior, SubmeshNodeName, MeshIndex, XMLSurfaceNodeBoundryExtent |
| XMLSurfaceNodeBoundry | Name, BaseY, ControllerID, ActorPos, NodeMesh, MeshIndex, Extent, Depth, SupportsVehicles |
| XMLRigidBodyProperties | Mass_Empty, Inertia, RadarCrossSection, RadarCrossSectionSide, RadarCrossSectionTop, RadarCrossSectionScale, BodyParts, X_Inertia, Y_Inertia, Z_Inertia, TotalMass, InertialPartShape, InertialPartOrientation |
| XMLInertialBody | Shape, Mass, R, H, W, D, Orientation |
| XMLGroundContactPoints | Vertices, Points, Mesh_lod, SubmeshName, Reaction, Friction, Damping, RotationFriction, RotationDamping |
| XMLGroundContactPointVertex | SubmeshName, Index, Point |
| XMLChassis | Wheels, Rollbars, Suspension |
| XMLAntiRollBar | WheelLeft, WheelRight, Ks |
| XMLSuspension | Name, SuspensionStiffness, SuspensionDamping |
| XMLWheel | MeshFile, SuspensionStiffness, SuspensionDamping, Steer, Position, RollAxis, SteerAxis, Mass, BrakeFriction, BrakeMainMax, BrakeParkMax, Drive, Radius, Width, Offset, SuspensionIndex, TirePressureStatic, LoadDecayRateStatic, TireStiffnessStatic, TreadFrictionStatic, TirePressure, LoadDecayRate, TireStiffness, TreadFriction, RelaxX, RelaxY, VxMin, RollingResistance, TireShapePoints, TireShapePower, SoundReaction, TireKindName, ParentObject, UserObject |
| XMLTire | Name, Radius, Width, Pressure, Stiffness, FrictionCoef, LoadDecayRate, TreadFriction, SkidSoundFile |
| XMLJetNozzle | Name, Position, PlumePosition, Percent, Yaw, Roll, Pitch, Diameter, VisualEffectFile, VisualEffectNode |
| XMLMotorTorque | TorqueCurve |
| XMLMotors | Motors |
| XMLFuelTanks | Tanks |
| XMLFuelTank | Name, MaxFuelLbs, FuelLbs, ValveOpen, FeedSelected |
| XMLFuelFeeds | Selected, Feeds |
| XMLFuelFeed | Name, Mode, Tanks |
| XMLStores | MountPoints, Items |
| XMLStore | MountName, Name, Loader, MountPoint, StoreObject |
| XMLMotor | Name, MaxRPM, MomentOfInertia, EngineFriction, MaxFrictionTorque, PeakTorque, CriticalAltitudeFt, RatedManifoldInHg, IdleManifoldInHg, StarterTorque, StarterCutoutRPM, LightOffRPM, FlameoutRPM, IdleRPM, IdleTorque, DryThrust, Afterburner, MaxMilitaryThrottlePosition, HeatSignature, MaxFuelLbs, FuelLbs, NormalFuelRate, AfterburnerFuelRate, FuelFeeds, DamageThreshold, CustomSmoke, SmokeColor, SmokeColorValue, SmokeOpacity, SmokeLife, SmokeSizeScale, SmokeSizeRate, PlumeEnabled, PlumeLengthFt, PlumeNormFraction, PlumeSpread, PlumeCoreColor, PlumeBodyColor, PlumeEdgeColor, PlumeIntensity, PlumeShimmer, PlumeHaloScale, PlumeHaloImage, PlumeTurboOnly, PlumeRimColor, PlumeRimScale, PlumeGlowIntensity, PlumeGlowColor, PlumeGlowScale, PlumeGlowIdle, PlumeGlowBandScale, PlumeGlowOffsetFt, Type, Sound, Sounds, Nozzles, Position, Transmission, Torque, VisualEffectImage, ThrustLapseExponent, ThrustAltitudeTable, ThrustAltitudeTableAb, ThrustMachTable, RamDragEnabled, FlameoutDensityRatio, FlameoutAltitudeFt, IdleFlameoutAltitudeFt, IdleN2, MaxN2, AbN2Boost, LightOffN2, StarterMaxN2, IdleThrustFraction, IdleFuelFlowPph, IdleEgtC, MilEgtC, AbEgtC, SpoolUpTimeSec, SpoolDownTimeSec, StarterSpoolTimeSec, ShutdownSpoolTimeSec, FlameoutSpoolTimeSec, LightOffDelaySec, EgtLagSec, IgnitionRequired, InitialMode, RelightMachMin, RelightAltitudeMaxFt, RelightN2Min, RatedPower, DesignRPM, IdleRatio, PowerLapseExponent, Psfc |
| XMLThrustTablePoint | AltitudeFt, Mach, Multiplier, XMLMotorSoundSrc |
| XMLMotorSound | LowFreq, HiFreq, LowVol, HiVol, LowSpeed, HiSpeed, SoundSource, SoundFile |
| XMLAirfoilLink | AirfoilIndex, GearRatio |
| XMLRotorLink | RotorIndex, GearRatio |
| XMLTrans | Type, GearRatios, ReverseGearRatio, Gear, ClutchPressure, ClutchFriction, ClutchType, FluidClutchStallRPM, FluidClutchEngageRPM, DriveRatio, Airfoils, Groups, AirfoilLinks, RotorLinks, VisualNodes, VisualMeshIndex |
| XMLGearRatio | Gear, Ratio, RotorVersion |
| XMLAerodynamics | RotorVersion, LiftTableFileName, CrossSectionAreas, CrossSectionDragCoefficients, WaveDragOnsetMach, WaveDragPeakMach, WaveDragPeakMultiplier, WaveDragSupersonicEndMach, WaveDragSupersonicEndMultiplier, BodyWaveDragScale, BodyWaveDragOnsetMach, SupersonicInducedDragScale, Airfoils, Rotors, ParasiteBodies, WindSound |
| XMLParasiteBody | Name, DefaultDeployFraction, DeployFrom, Areas, Cd, Position, DeployExponent, InterferenceFactor, TurbulenceIntensity, CharacteristicLength, Strouhal, Sound, SuppressCockpitInsulation, InsulationSuppressExponent |
| XMLAerodynamicsSounds | SoundFile, LowVelocity, HighVelocity, LowFrequency, HighFrequency, LowVolume, HighVolume, IgnoreInsulation, DensityExponent |
| XMLAirfoilAppendage | Chord, Angle, KFactor, CdFactor, Model, FlapType, FowlerExtension, CmFactor, AlphaStallShift |
| XMLAirfoilLeadingAppendage | Deflection, MaxDeflection, AlphaStallShift, ClIncrement, CdIncrement, AlphaScale |
| XMLAirfoil | Name, Width, Chord, Area, K, Cd, AR, Sweep, Dihedral, AOI, TrailingAppendage, LeadingAppendage, LiftTable, ControlMaxHingeMoment, ControlHingeArm, Position, RotationPos, RotationAxis, Ignore, Parent, IsProp, PropBlades, Propeller, MinPitch, MaxPitch, OptimalRPM, GovMotorIndex, GLimit, GLimitMaxDamage, Nodes, DamageThreshold, ShowDisc, DiscRadius, DiscEffect |
| XMLRotor | model, rotorConfiguration, rotorType, rotationAxis, rotorDirection, twistType, flappingState, groundEffect, surfaceFinish, tandemAnalysis, coaxialPosition, tandemPosition, syncroPosition, foilType, Name, Position, Orientation, rotorRadius, Nb, functionalRPM, rotorHeadRadius, re, rootDeviation, rootCutOut, bladeChord, bladeWashout, subdivision, bladeMass, bladeRadius, RootAirfoil, TipAirfoil, bladeCount, radius, effectiveRadius, effectiveRootCutout, chord, twist, liftSlope, liftOffset, drag, effectiveHingeOffset, pitchFlapCoupling, flapInertia, flapStiffness, designRPM, rotationalInertia, maxCollective, minCollective, maxLongCyclic, minLongCyclic, maxLatCyclic, minLatCyclic, cyclicFlapping, useDynamicInflow, forceScale, torqueScale, shaftTorqueScale, applyTorque, useAirfoilPolars |
| XMLHydrodynamics | Active, CrossSectionAreas, CrossDragCoefficients, HullSections |
| XMLHullSection | Position, Size |
| XMLKeyMap | ID, Key |
| XMLButtonMap | ID, Offset |
| XMLCommandTable | Keys, Buttons |
| XMLCommands | MasterModifiers, Cmds |
| XMLCmdFunction | Function, Arguments |
| XMLCmd | Option, Data, Onrelease, Onheld, Onpress, OnreleaseFunc, OnheldFunc, OnpressFunc, Id, Modifiers, Arguments, Name, Cmds, OperatorPos |
| XMLAxisController | Groups, Sections |
| XMLAxisSection | InputRangeFilter, InputRangeLow, InputRangeHigh, Name, Gain, Exponent, PreOffset, Scale, Offset, Max, Min, SpeedScale, Squared, Affects, Inertia, Damping, Vertices, Faces, NodeNames, MaterialNames, CenterVertex, CenterPoint, Behavior, Scaler, RotationType, RotationAxis, VisibilityFilter, VisibilityValue, VisibilityValueLow, VisibilityValueHigh, MeshIndex, Concat, AlwaysUpdate, VisualMap, Stairstep, Modulus, Floor, VisualMapKind |
| XMLAxisSectionVisualMap | Enabled, Kind, InputMinimum, InputMaximum, OutputAtMinimum, OutputAtMaximum, Points |
| XMLVisualMapPoint | Input, Output |
| XMLAxisSectionStairstep | Active, MinInput, MaxInput, MinOutput, MaxOutput, Percent, Steps, SectionBehavior, SectionRotationType, SectionVisibilityFilter |
| XMLAxisSectionRotationAxis | FromVertex, ToVertex |
| XMLSectionNodeName | Name |
| XMLSectionMaterialName | Name |
| XMLAxisGroup | Sections, Name, Source, SourceIndex, ControllerID, Exponent, OperatorPosition |
| XMLAxisGroupSections | SectionName, Scaler, Relative, AffectsTarget, AffectsAxis, AffectsItem |
| XMLAffects | Target, Item, Axis, MotorIndex, Index, SubIndex, Scaler, Offset, TargetName, Disabled, RetractedValue, DeployedValue |
| XMLAvionics | Actions, Actuators, AutoPilots, Cameras, Inputs, Radios, Data, XMLInputSources, XMLVelocityUnits, XMLRadioBand |
| XMLAvionicInput | Source, Units, Index, InputName, Groups, Arguments, Data, Function |
| XMLCustomState | Name, StringValue, FloatValue, DoubleValue, IntValue |
| XMLAction | Active, Name, Arguments, Data, Value, ID, Materials |
| XMLKeyframe | Groups, KeyframeValue, GroupValue |
| XMLActuator | Keyframes, Steps, Closevalue, Openvalue, Value, Rate, Groups, OnOpened, OnClosed, OnStepped, Name |
| XMLActuatorTrigger | Name, Arguments |
| XMLAutoPilot | CustomForce, Arguments, XMLCameraRenderScope |
| XMLCamera | Name, Location, Orientation, AspectRatio, Zoom, Color, ColorRGB, Materials, RenderScope, Size |
| XMLRadio | Name, FrequencyStart, FrequencyMin, FrequencyMax, Band, Sensitivity, GlobalCoord, Longitude, Latitude, LongitudeStr, LatitudeStr |
| Boundry | NorthWest, SouthEast, LowElevation, HighElevation, NorthWestLongitude, NorthWestLatitude, SouthEastLongitude, SouthEastLatitude, Center, Width, Depth, Height |
| Area | NorthWest, SouthEast, PeakElevation, Name, SourceFile, TopLevel, NorthWestLongitude, NorthWestLatitude, SouthEastLongitude, SouthEastLatitude, Center, Width, Depth, Height |
| ObjectNode | BaseObject, LoaderObject, loaderFile, startPosition, startElevation, startHeading, innerNodes, outerBoundry, innerBoundry, InnerExcludesOuter, StartLongitude, StartLatitude |
| XMLStartupProfile | Name, Default, Groups, EngineMode |
| XMLStartupGroup | Name, Value |
| XMLDynamicObjectList | Objects, Entries |
| XMLDynamicObject | Name, Homeplanet, Longitude, Latitude, Altitude, Heading, Pitch, Roll, LoaderFile, Ignore, Frozen, SnapToGround, StartupProfile, Livery, Speed, Unmanned, UnmannedArgs, LongitudeStr, LatitudeStr |
| XMLStartLoc | Name, Homeplanet, Longitude, Latitude, Altitude, SnapToGround, GroundElevation, Heading, Pitch, Roll, Speed, AutoOrbit, StartupProfile, LongitudeStr, LatitudeStr |
| XMLInterior | Panels, OperatorPositions |
| XMLOperatorPosition | OriginalLocation, OriginalOrientation, Location, VRLocation, Orientation, VROrientation, LookBehindDeltaX, ZoomFactor, Name, InsulationFactor |
| XMLInstrumentPanel | Instruments, Location, Orientation, Scale, Name |
| XMLInstrumentInstance | Name, X, Y, Z, Width, Height, Arguments, Avoinics, Disabled, UserObj |
| XMLWeapons | MountPoints, Guns, GunGroups, Missiles |
| XMLMountPoint | Location, Orientation, Name |
| XMLMissile | MountName, Loader, Name, GroupName, MountPoint, MissileObject, GunGroupID |
| XMLGun | MuzzleVelocity, Cd, Weight, TracerInterval, Interval, Initial, MaxRate, BarrelLength, RenderBloom, BloomSize, MuzzleFlashSize, CurrCount, MaxCount, ImageFile, ObjectFile, ObjectScale, ObjectParentNode, MountName, LocationOffset, DirectionOffset, GroupID, MaxLife, SoundFile, Name, MountPoint, GunMesh, SoundEffect, IsFiring, LastCycle |
| XMLGunGroup | Name, MaxRate, Guns, GunList, LastCycle, CycleId |
| XMLExtras | Catapults, ArresterWires, LaunchHook, ArresterHook, Transmitters |
| XMLArresterWire | Name, Anchor1, Anchor2 |
| XMLCatapult | Orientation, LaunchPosition, Length, Name, Offset, Velocity, OnEngaged, OnReleased, OnEngagedAction, OnReleasedAction |
| XMLLaunchHook | Enabled, Position, TargetCatapultLaunchSpeed, Engaged, Catapult |
| XMLArresterHook | Enabled, SubmeshNode, Position, Engaged, Arrested, XMLTransmitterType |
| XMLTransmitter | Active, Name, Type, Band, Frequency, Power, Bearing, Slope, RelativePosition |

## Supplied vehicle coverage

Each row lists the distinct values in the six supplied definitions.

| Field | Observed values |
|---|---|
| Motors/Motors/*/@Type | AdvancedTurbofanEngine, PistonEngine, TurbofanEngine |
| Motors/Motors/*/Transmission/@Type | BasicTransmission, LimitedSlip, PropTransmission |
| Commands/Cmds/*/@Onpress | ActuatorNextStep, ActuatorPreviousStep, AdjustBloomDeltaI, AdjustBloomFactor, AdjustGaussianSigma, AvionicsActionToggleActive, CallCustomStateIntAction, DownShift, EngageThrottle, LaunchCatapult, ReloadMissiles, RotateAboutZPress, Rudder, SetEngineStarterOn, SetGear1, SetGear2, SetGear3, SetGear4, SetGear5, SetGearNutral, SetGearReverse, Stick, Toggle4WD, Toggle4WDLowGear, ToggleActuator, ToggleControlGroup, ToggleEngineFuelCutoff, ToggleFrozen, ToggleHDRBlur, TogglePistonClutch, ToggleRotorLogging, ToggleWingLevelerEnabled, TuneRadioFrequency, UpShift |
| Commands/Cmds/*/@Onheld | AdjustGaussianSigma, ApplyBrake, AvionicsActionAddArgumentValue, IncreaseMaterialEmission, IncreaseOffset, IncreaseValue, MoveAirframe, SetEngineStarterOn, SteerLeft, SteerRight, Stick, ThrottleUp, TuneRadioCoarse |
| Commands/Cmds/*/@Onrelease | CallCustomStateIntAction, DisengageThrottle, ReleaseBrake, RotateAboutZRelease, Rudder, SetEngineStarterOff, Stick |
| Controls/Groups/*/@Source | Aileron, Elevator, LeftToe, None, RightToe, Rudder, Throttle, Throttle2, WingSweep |
| Controls/Sections/*/Behavior | Rotate, Scale, Translate, UVOffsets, Visibility |
| Controls/Sections/*/Affects/Target | Airfoil, MainBrakes, Motor, None, ParasiteBody, ParkBrakes, Rotor, Steering, Wheel |
| Avionics/Actions/*/Name | AccelerometerController, AirspeedIndicatorController, AltimeterController, AttdGyroController, BackupCameraController, ClockController, DirectionGyroController, DriveGearIndicatorController, F14AWG9, F14Camera, F14DDD, F14HSD, F14SweepGoverner, F14TID, F14VDI_ATTD, F14Weapons, MFD, RpmGovernor, TwoAxisInputController, VerticalSpeedIndicatorController |
| Avionics/Inputs/*/Source | Acceleration, Airspeed, AltitudeMSL, BankAngle, DirectionGyro, EngineSpeed, EngineTemp, FuelFlow, FuelQty, Function, ManifoldPressure, PitchAngle, RadarAltitude, Radio, ShaftRotationVelocity, Time, VerticalVelocity, WheelRPM, WingAOA, WingSweep |
| Avionics/Inputs/*/Units | Celsius, Coarse, Degrees, Feet, FeetPerMinute, FractionalDay, Frequency, Gs, InchesOfMercury, KNOTS, KilometersPerHour, Miles, MilesPerHour, NA, Percent, Pounds, PoundsPerHour, RotationsPerMinute |

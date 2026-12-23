// Every kind of block that this part reads: its name in the file, and the struct for what it holds.
// Kinds with the same contents have the same struct; Block::kind tells them apart.
#ifndef SEPTIM_MODELS_KINDS_H
#define SEPTIM_MODELS_KINDS_H

#include "septim/models/Blocks.h"

// clang-format off
#define SEPTIM_MODELS_KINDS(X) \
    /* The scene */ \
    X(NiNode, Node) X(AvoidNode, Node) X(RootCollisionNode, Node) X(NiBillboardNode, BillboardNode) \
    X(NiSwitchNode, SwitchNode) X(NiLODNode, LodNode) X(NiSortAdjustNode, SortNode) \
    X(NiRangeLODData, RangeLevels) X(NiScreenLODData, ScreenLevels) \
    X(NiAmbientLight, Light) X(NiDirectionalLight, Light) X(NiPointLight, PointLight) X(NiSpotLight, SpotLight) \
    X(NiTextureEffect, TextureEffect) X(NiCamera, Camera) \
    /* Geometry and skin */ \
    X(NiTriShape, Shape) X(NiTriStrips, Shape) X(NiLines, Shape) \
    X(NiTriShapeData, TrianglesData) X(NiTriStripsData, StripsData) X(NiLinesData, LinesData) \
    X(NiSkinInstance, SkinInstance) X(NiSkinData, SkinData) X(NiSkinPartition, SkinPartition) \
    /* Properties and pictures */ \
    X(NiAlphaProperty, AlphaProperty) X(NiDitherProperty, FlagProperty) X(NiFogProperty, FogProperty) \
    X(NiMaterialProperty, MaterialProperty) X(NiShadeProperty, FlagProperty) X(NiSpecularProperty, FlagProperty) \
    X(NiStencilProperty, StencilProperty) X(NiTexturingProperty, TexturingProperty) \
    X(NiVertexColorProperty, VertexColorProperty) X(NiWireframeProperty, FlagProperty) \
    X(NiZBufferProperty, DepthProperty) \
    X(NiSourceTexture, SourceTexture) X(NiSourceCubeMap, SourceTexture) X(NiPixelData, PixelData) \
    X(NiPersistentSrcTextureRendererData, PixelData) X(NiPalette, Palette) \
    /* Extra data */ \
    X(NiExtraData, ExtraData) X(NiBinaryExtraData, BinaryExtra) X(NiStringExtraData, TextExtra) \
    X(NiIntegerExtraData, NumberExtra) X(BSXFlags, NumberExtra) X(NiBooleanExtraData, FlagExtra) \
    X(NiFloatExtraData, FloatExtra) X(NiFloatsExtraData, FloatsExtra) X(NiIntegersExtraData, NumbersExtra) \
    X(NiStringsExtraData, TextsExtra) X(NiVectorExtraData, VectorExtra) X(NiColorExtraData, ColorExtra) \
    X(NiTextKeyExtraData, TextKeys) X(BSBound, BoundExtra) X(BSFurnitureMarker, FurnitureExtra) \
    /* Keys and curves */ \
    X(NiKeyframeData, TransformData) X(NiTransformData, TransformData) X(NiFloatData, FloatData) \
    X(NiPosData, Vec3Data) X(NiColorData, ColorData) X(NiBoolData, ByteData) X(NiUVData, UvKeys) \
    X(NiVisData, VisibilityKeys) X(NiPSysEmitterCtlrData, EmitterKeys) X(NiMorphData, MorphData) \
    X(NiBSplineData, SplineData) X(NiBSplineBasisData, SplineBasis) \
    /* Interpolators */ \
    X(NiTransformInterpolator, TransformInterpolator) X(NiFloatInterpolator, FloatInterpolator) \
    X(NiBoolInterpolator, ByteInterpolator) X(NiBoolTimelineInterpolator, ByteInterpolator) \
    X(NiPoint3Interpolator, Vec3Interpolator) X(NiPathInterpolator, PathInterpolator) \
    X(NiLookAtInterpolator, LookAtInterpolator) X(NiBSplineTransformInterpolator, SplineTransform) \
    X(NiBSplineCompTransformInterpolator, PackedSplineTransform) X(NiBSplineFloatInterpolator, SplineInterpolator) \
    X(NiBSplineCompFloatInterpolator, PackedSplineFloat) X(NiBSplinePoint3Interpolator, SplineVec3) \
    X(NiBSplineCompPoint3Interpolator, SplineVec3) X(NiBlendBoolInterpolator, BlendByte) \
    X(NiBlendFloatInterpolator, BlendFloat) X(NiBlendPoint3Interpolator, BlendVec3) \
    X(NiBlendTransformInterpolator, BlendTransform) \
    /* Controllers and sequences */ \
    X(NiControllerManager, ControllerManager) X(NiControllerSequence, Sequence) \
    X(NiStringPalette, TextPalette) X(NiDefaultAVObjectPalette, ObjectPalette) \
    X(NiMultiTargetTransformController, TargetsController) X(NiTransformController, SingleController) \
    X(NiKeyframeController, SingleController) X(BSKeyframeController, TwoDataController) \
    X(NiAlphaController, SingleController) \
    X(NiVisController, SingleController) X(NiLightDimmerController, SingleController) \
    X(NiMaterialColorController, ColorController) X(NiLightColorController, ColorController) \
    X(NiFlipController, FlipController) X(NiTextureTransformController, TextureMoveController) \
    X(NiFloatExtraDataController, ExtraDataController) X(NiGeomMorpherController, MorphController) \
    X(NiLookAtController, LookAtController) X(NiPathController, PathController) X(NiUVController, UvController) \
    X(NiBSBoneLODController, BoneLodController) X(NiBoneLODController, BoneLodController) \
    X(bhkBlendController, RawController) \
    /* Particles */ \
    X(NiParticleSystem, ParticleSystem) X(NiMeshParticleSystem, ParticleSystem) \
    X(NiPSysData, ParticleSystemData) X(NiMeshPSysData, MeshParticleData) \
    X(NiPSysAgeDeathModifier, AgeDeathModifier) X(NiPSysBombModifier, BombModifier) \
    X(NiPSysBoundUpdateModifier, BoundModifier) X(NiPSysColliderManager, ColliderModifier) \
    X(NiPSysColorModifier, ColorModifier) X(NiPSysDragModifier, DragModifier) \
    X(NiPSysGravityModifier, GravityModifier) X(NiPSysGrowFadeModifier, GrowFadeModifier) \
    X(NiPSysMeshUpdateModifier, LinksModifier) X(NiPSysPositionModifier, Modifier) \
    X(NiPSysRotationModifier, RotationModifier) X(NiPSysSpawnModifier, SpawnModifier) \
    X(BSParentVelocityModifier, FloatModifier) X(BSWindModifier, FloatModifier) \
    X(NiPSysAirFieldModifier, AirField) X(NiPSysDragFieldModifier, DragField) \
    X(NiPSysGravityFieldModifier, DirectionField) X(NiPSysVortexFieldModifier, DirectionField) \
    X(NiPSysRadialFieldModifier, RadialField) X(NiPSysTurbulenceFieldModifier, TurbulenceField) \
    X(NiPSysBoxEmitter, BoxEmitter) X(NiPSysCylinderEmitter, CylinderEmitter) \
    X(NiPSysSphereEmitter, SphereEmitter) X(NiPSysMeshEmitter, MeshEmitter) X(BSPSysArrayEmitter, VolumeEmitter) \
    X(NiPSysPlanarCollider, PlaneCollider) X(NiPSysSphericalCollider, SphereCollider) \
    X(NiPSysUpdateCtlr, Controller) X(NiPSysResetOnLoopCtlr, Controller) X(NiPSysEmitterCtlr, EmitterController) \
    X(NiPSysModifierActiveCtlr, ParticleController) X(NiPSysEmitterDeclinationCtlr, ParticleController) \
    X(NiPSysEmitterDeclinationVarCtlr, ParticleController) X(NiPSysEmitterInitialRadiusCtlr, ParticleController) \
    X(NiPSysEmitterLifeSpanCtlr, ParticleController) X(NiPSysEmitterSpeedCtlr, ParticleController) \
    X(NiPSysEmitterPlanarAngleCtlr, ParticleController) X(NiPSysEmitterPlanarAngleVarCtlr, ParticleController) \
    X(NiPSysGravityStrengthCtlr, ParticleController) X(NiPSysInitialRotAngleCtlr, ParticleController) \
    X(NiPSysInitialRotAngleVarCtlr, ParticleController) X(NiPSysInitialRotSpeedCtlr, ParticleController) \
    X(NiPSysInitialRotSpeedVarCtlr, ParticleController) X(NiPSysFieldAttenuationCtlr, ParticleController) \
    X(NiPSysFieldMagnitudeCtlr, ParticleController) X(NiPSysFieldMaxDistanceCtlr, ParticleController) \
    X(NiPSysAirFieldAirFrictionCtlr, ParticleController) X(NiPSysAirFieldInheritVelocityCtlr, ParticleController) \
    X(NiPSysAirFieldSpreadCtlr, ParticleController) \
    /* Collision */ \
    X(bhkCollisionObject, CollisionObject) X(bhkSPCollisionObject, CollisionObject) \
    X(bhkPCollisionObject, CollisionObject) X(bhkBlendCollisionObject, BlendCollision) \
    X(bhkRigidBody, RigidBody) X(bhkRigidBodyT, RigidBody) X(bhkSimpleShapePhantom, Phantom) \
    X(bhkAabbPhantom, BoxPhantom) X(bhkSphereShape, RoundShape) X(bhkBoxShape, BoxShape) \
    X(bhkCapsuleShape, CapsuleShape) X(bhkConvexVerticesShape, HullShape) X(bhkMultiSphereShape, MultiBallShape) \
    X(bhkTransformShape, TransformShape) X(bhkConvexTransformShape, TransformShape) \
    X(bhkConvexSweepShape, SweepShape) X(bhkListShape, ListShape) X(bhkConvexListShape, HullListShape) \
    X(bhkMoppBvTreeShape, TreeShape) X(bhkNiTriStripsShape, StripsShape) \
    X(bhkPackedNiTriStripsShape, PackedShape) X(hkPackedNiTriStripsData, PackedShapeData) X(bhkMeshShape, MeshShape) \
    X(bhkHingeConstraint, HingeConstraint) X(bhkLimitedHingeConstraint, LimitedHingeConstraint) \
    X(bhkRagdollConstraint, RagdollConstraint) X(bhkMalleableConstraint, MalleableConstraint) \
    X(bhkPrismaticConstraint, SliderConstraint) X(bhkStiffSpringConstraint, SpringConstraint) \
    X(bhkBallAndSocketConstraint, BallConstraint) X(bhkBallSocketConstraintChain, BallChain) \
    X(bhkBreakableConstraint, BreakableConstraint) X(bhkLiquidAction, LiquidAction) \
    X(bhkOrientHingedBodyAction, HingedAction)
// clang-format on

namespace septim::models
{

enum class Kind : std::uint16_t
{
    Unknown, // An UnknownBlock.
#define SEPTIM_MODELS_X(name, Struct) name,
    SEPTIM_MODELS_KINDS(SEPTIM_MODELS_X)
#undef SEPTIM_MODELS_X
        Count
};

} // namespace septim::models

#endif

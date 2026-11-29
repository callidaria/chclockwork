#ifndef SCRIPT_PARCOUR_HEADER
#define SCRIPT_PARCOUR_HEADER


#include "../../core/renderer.h"
#include "../../core/input.h"
#include "../../core/wheel.h"

// boundaries
constexpr vec2 TEST_FIELD_DIMENSION = vec2(10.f,10.f);
constexpr vec2 TEST_CHAR_DIMENSION = vec2(.5f,.25f);

// movement
constexpr f32 TEST_MOVEMENT_SPEED = .75f;
constexpr f32 TEST_JUMP_SPEED = 2;
constexpr f32 TEST_JUMP_HEIGHT = 1.5f;
constexpr f32 TEST_ROLL_SPEED = 1.5f;

// environment
constexpr u8 TEST_LIGHTBULB_COUNT = 8;


enum MovementState : u8
{
	MOVE_STANDARD,
	MOVE_JUMPING,
	MOVE_ROLLING,
	MOVE_FALLING,
	MOVE_CELEBRATING,
};

enum AnimationState : u8
{
	DANIM_JUMPING,
	DANIM_ROLLING,
	DANIM_WALKING,
	DANIM_IDLE,
	DANIM_UNUSED,
	DANIM_CELEBRATE,
	DANIM_COUNT
};

struct BallIndex
{
	vec3 position = vec3(0);
	f32 scale = 1.f;
	vec3 colour = vec3(1);
	vec2 material = vec2(0,.4f);
};


class ParcourParcs
{
public:
	void init();
	void update();
	void vanish();

private:
	// render components
	lptr<GeometryBatch> m_AnimBatch;
	AnimatedMesh m_DudeMesh = AnimatedMesh("./res/test/me.dae");  // FIXME this should not be constructor
	GeometryTuple* m_Dude;

	// state
	MovementState m_MoveState = MOVE_STANDARD;

	// movement
	vec3 m_PlayerPosition = vec3(0,0,.8f);
	vec3 m_MoveDirection;
	f32 m_PlayerRotation;
	vec3 m_PosDelta = vec3(.0f);
	TargetMomentumSnap m_PlayerMomentum = TargetMomentumSnap(.15f);
	TargetMomentumSnap m_PlayerAttitude = TargetMomentumSnap(.25f);

	// object info
	ObjectTransform m_FloorInfo;
	ObjectTransform m_Box15Info;
	ObjectTransform m_Box16Info;
	ObjectTransform m_SphereInfo;
	ObjectTransform m_DudeInfo;

	// transforms
	Transform3D m_FloorTransform;
	Transform3D m_Box15Transform;
	Transform3D m_Box16Transform;
	Transform3D m_SphereTransform;
	Transform3D m_DudeTransform;
	// FIXME bloat

	// positional correction
	mat4* m_SpineJointTransform;
};


#endif

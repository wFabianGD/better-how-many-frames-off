// Everything that differs between the Geometry Dash versions this mod is built for. The code is
// written for 2.2091; this makes it build for 2.2081 too. The SDK you build with decides which one.
//
// Include this last: it renames fields.
#pragma once

#if GEODE_COMP_GD_VERSION >= 22091

// Fields only the 2.2091 bindings have.
#define ONLY_GD_22091(...) __VA_ARGS__

#else

#define ONLY_GD_22091(...)

// The 2.2091 bindings gave many fields proper names. The fields themselves are the same ones, in
// the same place, in 2.2081: its bindings only call them something else. Each pair was matched by
// its position in the class and its type.

// PlayerObject
#define m_prevCollisionBottom m_unk50C
#define m_prevCollisionTop m_unk510
#define m_noPotentialSlope m_unk669
#define m_slopeCenterOffset unk_584
#define m_slopeIsDownhill m_slopeFlipGravityRelated
#define m_ballSpinning m_isBallRotating2
#define m_ringJumpedSincePress m_padRingRelated
#define m_hasStartedFalling m_maybeIsFalling
#define m_landedSinceFlip m_isOnGround3
#define m_usedRingThisStep m_ringJumpRelated
#define m_usedRings m_ringRelatedSet
#define m_specialGroundHit m_maybeSpriteRelated
#define m_lastSlopeSnapY m_unk3d0
#define m_lastSlopeSnapOffset m_blackOrbRelated
#define m_lastSlopeSnapAtFarEdge m_unk3e0
#define m_lastSlopeSnapAtNearEdge m_unk3e1
#define m_statePreJump m_stateRingJump2
#define m_brokeBlockSincePress m_maybeTouchedBreakableBlock
#define m_slopeResnapped m_maybeUpsideDownSlope
#define m_reverseCooldown m_reverseRelated
#define m_reverseSyncStep m_maybeReverseAcceleration
#define m_ballRollSpeed m_xVelocityRelated2
#define m_lastPlayerPos m_shipRotation
#define m_lastRotation m_unkUnused3
#define m_touchingGround m_isOnGround2
#define m_decelerationRamp m_platformerVelocityRelated
#define m_isRising m_maybeIsBoosted
#define m_lastGroundXDeltaTime m_scaleXRelatedTime
#define m_diagonalYStep m_yVelocityRelated3
#define m_followSampleTimer m_unk838
#define m_stateNoWallPush m_maybeStateForce2
#define m_platformXMove m_scaleXRelated
#define m_hasPlatformMomentum m_maybeHasStopped
#define m_platformMomentum m_xVelocityRelated
#define m_forcedSlopeSlide m_maybeGoingCorrectSlopeDirection
#define m_slopeSpeedBonus m_maybeSlopeForce
#define m_platformRideTime m_physDeltaRelated
#define m_wasTouchingGround m_isOnGround4
#define m_slopeJumpCount m_maybeSlidingTime
#define m_slopeJumpResetTime m_maybeSlidingStartTime
#define m_forcedSlideLeft m_platformerMovingLeft
#define m_forcedSlideRight m_platformerMovingRight
#define m_lastSlideLeft m_isSlidingRight
#define m_slideSlopeAngle m_maybeChangedDirectionAngle

// GJGameState
#define m_flyCameraY m_unkInt10
#define m_portalYDuringZoom m_unkBool6
#define m_flyCameraTargetY m_unkInt14
#define m_flyGroundActive m_unkBool7
#define m_stepCommandIndex m_unkUint4
#define m_player1GoingSideways m_unkBool20
#define m_player1GoingLeft m_unkBool21
#define m_maxPortalY m_unkUint17

#endif

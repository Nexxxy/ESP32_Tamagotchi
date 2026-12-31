/*
 * LUXEL - the graphics of the actor catalog (Actors.h). Internal to the library: Actors.cpp puts these functions into its tables.
 *
 * Everything is built from scene elements and figures (Scene::figure): no bitmaps, no state, no RAM of its own. A graphic is a
 * pure function of the actor and the stage, so a frame that looks like the last one is not sent again.
 */
#ifndef LUXEL_ACTORART_H
#define LUXEL_ACTORART_H

#include "LUXEL/Actors.h"

namespace luxel {
namespace art {

// The things; the ground shadow of a thing is drawn separately, below all things.
void drawRunner(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawCrate(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawBird(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawStone(Scene& scene, const Actor& actor, const ActorStage& stage);
void shadowRunner(Scene& scene, const Actor& actor, const ActorStage& stage);
void shadowCrate(Scene& scene, const Actor& actor, const ActorStage& stage);
void shadowBird(Scene& scene, const Actor& actor, const ActorStage& stage);
void shadowStone(Scene& scene, const Actor& actor, const ActorStage& stage);

void drawMeadow(Scene& scene, const ActorStage& stage);
void drawObstacleRunSplash(Scene& scene);

// Space shooter (SpaceArt.cpp): there is no ground, so these things cast no shadow.
void drawShip(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawFlyer(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawWobbler(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawGunner(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawRock(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawExtraShot(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawExtraBomb(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawExtraHeart(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawBoss(Scene& scene, const Actor& actor, const ActorStage& stage);
void drawBlast(Scene& scene, const Actor& actor, const ActorStage& stage);
inline void noShadow(Scene&, const Actor&, const ActorStage&) {}

void drawSpace(Scene& scene, const ActorStage& stage);
void drawSpaceShooterSplash(Scene& scene);

}  // namespace art
}  // namespace luxel

#endif /* LUXEL_ACTORART_H */

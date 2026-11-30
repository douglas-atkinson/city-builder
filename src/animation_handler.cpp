#include <cstddef>
#include <vector>

#include "animation_handler.h"

Animation::Animation(unsigned int startFrame, unsigned int endFrame, float duration)
	: startFrame(startFrame), endFrame(endFrame), duration(duration)
{}

AnimationHandler::AnimationHandler()
	: AnimationHandler(sf::IntRect())
{}

AnimationHandler::AnimationHandler(const sf::IntRect& frameSize)
	: t(0.0f), currentAnim(-1), frameSize(frameSize)
{}

void AnimationHandler::update(const float dt) {
	if (currentAnim < 0 || static_cast<std::size_t>(currentAnim) >= animations.size()) return;

	float duration = animations[currentAnim].duration;

	/* A zero (or negative) duration would divide by zero below */
	if (duration <= 0.0f) return;

	/* Check if the animation has progressed to a new from and if so change to the next frame. */
	if (int((t + dt) / duration) > int(t / duration)) {
		/* Calculate the frame number */
		int frame = int((t + dt) / duration);

		/* Adjust for looping */
		frame %= animations[currentAnim].getLength();

		/* Set the aprite to the new frame */
		sf::IntRect rect = frameSize;
		rect.position.x = rect.size.x * frame;
		rect.position.y = rect.size.y * currentAnim;
		bounds = rect;
	}

	/* Increment the time elapsed */
	t += dt;
	/* Adjust for looping */
	if (t > duration * animations[currentAnim].getLength()) {
		t = 0.0f;
	}
}

void AnimationHandler::addAnim(const Animation& anim) {
	animations.push_back(anim);
}
void AnimationHandler::changeAnim(unsigned int animID) {
	// Do not change the animation if the animation is currently acitive or
	// the new animation does not exist
	if (animID >= animations.size() || currentAnim == static_cast<int>(animID))
		return;

	// Set the current animation
	currentAnim = static_cast<int>(animID);
	// Update the animation bounds
	sf::IntRect rect = frameSize;
	rect.position.y = rect.size.y * currentAnim;
	bounds = rect;
	t = 0.0;

}

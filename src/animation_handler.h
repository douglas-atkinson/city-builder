#ifndef ANIMATION_HANDLER_H
#define ANIMATION_HANDLER_H

#include <SFML/Graphics/Rect.hpp>
#include <vector>

class Animation {
public:
	unsigned int startFrame;
	unsigned int endFrame;

	float duration;

	Animation(unsigned int startFrame, unsigned int endFrame, float duration);

	unsigned int getLength() const { return endFrame - startFrame + 1; }
};

class AnimationHandler {
private:
	/* Array of animations */
	std::vector<Animation> animations;

	/* Current time since the animation loop started */
	float t;

	int currentAnim;

public:
	/* Add a new animation */
	void addAnim(const Animation& anim);

	/* Update the current frame of animation. dt is the time since
	 * the update was last called (i.e. the time for on frame to be
	 *  exectuted) */
	void update(const float dt);

	/* Change the animation, resetting t in the process */
	void changeAnim(unsigned int animNum);

	/* Current section of the texture that should be displayed */
	sf::IntRect bounds;

	/* Pixel dimensions of each individual frame */
	sf::IntRect frameSize;

	AnimationHandler();
	AnimationHandler(const sf::IntRect& frameSize);
};

#endif /* ANIMATION_HANDLER_H */

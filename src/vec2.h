#ifndef VEC2_H
#define VEC2_H

/* Small 2D vectors for the game logic (Map, City), which doesn't use SFML.
 * Code that talks to SFML converts at the boundary, e.g. sf::Vector2f(v.x, v.y). */

/* Map tile coordinates (x along a row, y down the rows) */
struct Vec2i {
	int x = 0;
	int y = 0;
};

/* World coordinates: the 2D space the map is drawn in (the camera looks at a part of it) */
struct Vec2f {
	float x = 0.0f;
	float y = 0.0f;
};

#endif /* VEC2_H */

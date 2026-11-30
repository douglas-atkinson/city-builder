#ifndef MAP_RENDERER_H
#define MAP_RENDERER_H

#include <SFML/Graphics.hpp>
#include <map>
#include <utility>
#include <vector>

#include "animation_handler.h"
#include "map.h"
#include "tile.h"

/* How a tile type looks. Its sprite sheet has one row per tile variant and one column
 * per animation frame; each frame is (2 * tileSize) x (height * tileSize) pixels. */
struct TileArt {
	const sf::Texture* texture;

	/* Sprite height in tiles: 1 for flat tiles, more for buildings that stick up */
	int height;

	/* One animation per tile variant (sprite sheet row) */
	std::vector<Animation> animations;
};

using TileArtAtlas = std::map<TileType, TileArt>;

/* Draws a Map with a handful of draw calls instead of one per tile.
 * Call update() once per frame (it advances the animations and builds the vertex arrays
 * from the map), then draw it like any sf::Drawable (window.draw(mapRenderer)).
 *
 * Tiles used to be drawn one by one, back to front (row by row). The same picture is
 * produced by:
 *   1. all flat tiles (height 1), one batch (draw call) per tile type, in any order:
 *      flat sprites stay inside their own diamond and have no semi-transparent pixels,
 *      so they never overlap each other and their order doesn't matter;
 *   2. then all taller tiles (buildings), back to front, one batch per run of buildings
 *      that share a texture: a building can cover the tiles behind it, but no flat tile
 *      covers any part of a building.
 * Each sprite sheet keeps its own texture, so texture sampling is unchanged, and at normal
 * zoom, zoomed in, and any window size every pixel is the same as drawing the tiles one by
 * one. Zoomed out (x2 or more), a screen pixel on the border between two different flat
 * tiles can sample a visible texel from both, so a few hundred border pixels may show the
 * neighbouring tile instead (invisible in practice). New tile art must keep the two
 * properties above (flat art inside the diamond, buildings taller than 1 tile). */
class MapRenderer : public sf::Drawable {
private:
	struct TypeArt {
		const sf::Texture* texture;
		int height;                 // sprite height in tiles
		int variants;               // number of sprite sheet rows (animations)
	};

	/* Consecutive buildings sharing a texture: vertices [first, first + count) of tallVertices */
	struct Run {
		const sf::Texture* texture;
		std::size_t first;
		std::size_t count;
	};

	int tileSize;

	std::map<TileType, TypeArt> art;

	/* One animation clock per (tile type, variant), shared by every tile showing it */
	std::map<std::pair<TileType, int>, AnimationHandler> clocks;

	/* Two triangles (6 vertices) per tile, rebuilt by update() */
	std::map<TileType, std::vector<sf::Vertex>> flatVertices;   // one batch per flat tile type
	std::vector<sf::Vertex> tallVertices;                       // buildings, back to front
	std::vector<Run> tallRuns;
	std::vector<sf::Vertex> problemVertices;                    // red diamonds, drawn last

public:
	MapRenderer(const TileArtAtlas& tileArt, int tileSize);

	/* Advance the animations by dt and rebuild the vertex arrays from the map (tile types and
	 * variants, and which tiles are selected). If problems is given (one value per tile, as
	 * City::getProblemFlags()), tiles with a non-zero value get a see-through red diamond over
	 * their ground (a colour tint would not show on every sprite, e.g. blue shops). */
	void update(const Map& map, float dt, const std::vector<int>* problems = nullptr);

	/* Draw the map as of the last update(), in world coordinates */
	void draw(sf::RenderTarget& target, sf::RenderStates states) const override;
};

#endif /* MAP_RENDERER_H */

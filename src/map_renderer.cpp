#include <SFML/Graphics.hpp>
#include <algorithm>

#include "map_renderer.h"

/* Colour multiplied into selected tiles (shades them grey) */
static const sf::Color selectedColor(0x7d, 0x7d, 0x7d);

MapRenderer::MapRenderer(const TileArtAtlas& tileArt, int tileSize)
	: tileSize(tileSize)
{
	for (const auto& [type, tile] : tileArt) {
		this->art.insert_or_assign(type, TypeArt{
			tile.texture,
			sf::IntRect({ 0, 0 }, { tileSize * 2, tileSize * tile.height }),
			tile.height,
			tile.animations });
	}
}

AnimationHandler& MapRenderer::clockFor(TileType type, int variant, const TypeArt& typeArt, float dt) {
	const auto key = std::make_pair(type, variant);
	auto found = this->clocks.find(key);
	if (found != this->clocks.end()) return found->second;

	/* New clock: start the variant's animation and advance it by this frame's dt,
	 * as each tile's own animation used to be on the first frame it was drawn */
	AnimationHandler& clock = this->clocks.try_emplace(key, typeArt.frameSize).first->second;
	for (const auto& animation : typeArt.animations) clock.addAnim(animation);
	clock.changeAnim(variant);
	clock.update(dt);
	return clock;
}

void MapRenderer::draw(sf::RenderTarget& target, const Map& map, float dt) {
	/* Advance every existing animation clock once per frame */
	for (auto& [key, clock] : this->clocks) clock.update(dt);

	for (auto& [type, vertices] : this->flatVertices) vertices.clear();
	this->tallVertices.clear();
	this->tallRuns.clear();

	/* Back to front: row by row, the order the tiles were always drawn in */
	for (int y = 0; y < map.height; ++y) {
		for (int x = 0; x < map.width; ++x) {
			const int pos = y * map.width + x;
			const Tile& tile = map.tiles[pos];

			const auto found = this->art.find(tile.tileType);
			if (found == this->art.end() || found->second.animations.empty() || tile.tileVariant < 0) continue;
			const TypeArt& typeArt = found->second;

			/* A zone can grow one level past its last sprite row; it keeps showing the last row */
			const int variant = std::min(tile.tileVariant, int(typeArt.animations.size()) - 1);
			const sf::IntRect frame = this->clockFor(tile.tileType, variant, typeArt, dt).bounds;

			/* Taller sprites stick up above the tile: their top-left is (height - 1) tiles higher */
			const sf::Vector2f topLeft = map.tileToWorld(x, y) - sf::Vector2f(0.0f, float(this->tileSize * (typeArt.height - 1)));
			const sf::Vector2f size(frame.size);
			const sf::Vector2f texTopLeft(frame.position);
			const sf::Color color = map.selected[pos] ? selectedColor : sf::Color::White;

			/* Same two triangles as an sf::Sprite: (top-left, bottom-left, top-right), (bottom-left, top-right, bottom-right) */
			const sf::Vertex tl{ topLeft,                           color, texTopLeft };
			const sf::Vertex bl{ topLeft + sf::Vector2f(0, size.y), color, texTopLeft + sf::Vector2f(0, size.y) };
			const sf::Vertex tr{ topLeft + sf::Vector2f(size.x, 0), color, texTopLeft + sf::Vector2f(size.x, 0) };
			const sf::Vertex br{ topLeft + size,                    color, texTopLeft + size };
			const auto quad = { tl, bl, tr, bl, tr, br };

			if (typeArt.height <= 1) {
				auto& vertices = this->flatVertices[tile.tileType];
				vertices.insert(vertices.end(), quad);
			}
			else {
				if (this->tallRuns.empty() || this->tallRuns.back().texture != typeArt.texture)
					this->tallRuns.push_back(Run{ typeArt.texture, this->tallVertices.size(), 0 });
				this->tallVertices.insert(this->tallVertices.end(), quad);
				this->tallRuns.back().count += 6;
			}
		}
	}

	sf::RenderStates states;
	for (const auto& [type, vertices] : this->flatVertices) {
		if (vertices.empty()) continue;
		states.texture = this->art.at(type).texture;
		target.draw(vertices.data(), vertices.size(), sf::PrimitiveType::Triangles, states);
	}
	for (const Run& run : this->tallRuns) {
		states.texture = run.texture;
		target.draw(this->tallVertices.data() + run.first, run.count, sf::PrimitiveType::Triangles, states);
	}
}

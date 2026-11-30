#ifndef GUI_H
#define GUI_H

#include <vector>
#include <utility>
#include <string>
#include <optional>

#include <SFML/Graphics.hpp>

class GuiStyle {
public:
	sf::Color bodyCol;
	sf::Color bodyHighlightCol;
	sf::Color borderCol;
	sf::Color borderHighlightCol;
	sf::Color textCol;
	sf::Color textHighlightCol;
	sf::Font* font;

	float borderSize;

	GuiStyle(sf::Font* font, float borderSize, sf::Color bodyCol, sf::Color borderCol,
		sf::Color textCol, sf::Color bodyHighlightCol, sf::Color borderHighlightCol,
		sf::Color textHighlightCol);
	GuiStyle();
};

class GuiEntry {
public:
	// Handles appearance of the entry. Its position is relative to the Gui (see Gui::layoutEntries)
	sf::RectangleShape shape;

	// String returned when the entry is activated
	std::string message;

	// Test displayed on the entry
	sf::Text text;

	GuiEntry(const std::string& message, sf::RectangleShape shape, sf::Text text);
};

/* A menu: a list of entries laid out vertically or horizontally.
 * Position it like any sf::Transformable (setPosition, setOrigin); the change takes effect
 * immediately. A new Gui is hidden: call show() to make it visible. */
class Gui : public sf::Transformable, public sf::Drawable {
private:
	// If true the menu entries will be horizontally, not verticall, adjacent
	bool horizontal;

	GuiStyle style;

	sf::Vector2f dimensions;

	int padding;

	// Place each entry next to the previous one, relative to the Gui's own position
	void layoutEntries();

public:
	std::vector<GuiEntry> entries;
	bool visible;

	/* Only the first this many entries are drawn and counted in getSize() (all by default) */
	int visibleEntries;

	Gui(sf::Vector2f dimensions, int padding, bool horizontal,
		const GuiStyle& style, std::vector<std::pair<std::string, std::string>> entryLabels);

	sf::Vector2f getSize() const;

	// Return the entry that the mouse is hovering over.
	// Returns -1 if the mouse is outside of the Gui, or the Gui is hidden
	int getEntry(const sf::Vector2f mousePos) const;

	// Change the text of an entry
	void setEntryText(int entry, const std::string& text);

	// Change the size of each entry
	void setDimensions(sf::Vector2f size);

	// Draw the menu (if visible) at the Gui's position
	void draw(sf::RenderTarget& target, sf::RenderStates states) const override;

	void show();

	void hide();

	// Draw only the first count entries (e.g. a tooltip with fewer lines this time)
	void setVisibleEntries(int count);

	// Highlights an entry of the menu (-1 = none)
	void highlight(const int entry);

	// Return the message bound to the entry, or nothing if there is no such entry
	// (e.g. the mouse is not over the Gui)
	std::optional<std::string> activate(const int entry) const;
	std::optional<std::string> activate(const sf::Vector2f mousePos) const;
};

/* Three bars showing how much the city wants more residential (R, green), commercial
 * (C, blue), and industrial (I, yellow) zones. Each value is from -1 to +1: the bar grows up
 * from the middle line when more is wanted and down when there is too much. */
class DemandMeters : public sf::Drawable, public sf::Transformable {
private:
	std::vector<sf::Text> labels;
	double values[3] = { 0, 0, 0 };

public:
	explicit DemandMeters(const sf::Font& font);

	void setValues(double residential, double commercial, double industrial);

	// Size of the whole panel, in pixels
	sf::Vector2f getSize() const;

	void draw(sf::RenderTarget& target, sf::RenderStates states) const override;
};

#endif // GUI_H
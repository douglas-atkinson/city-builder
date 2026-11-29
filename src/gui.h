#ifndef GUI_H
#define GUI_H

#include <vector>
#include <utility>
#include <string>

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
	// Handles appearance of the entry
	sf::RectangleShape shape;

	// String returned when the entry is activated
	std::string message;

	// Test displayed on the entry
	sf::Text text;

	GuiEntry(const std::string& message, sf::RectangleShape shape, sf::Text text);

	//GuiEntry();
};

class Gui : public sf::Transformable, public sf::Drawable {
private:
	// If true the menu entries will be horizontally, not verticall, adjacent
	bool horizontal;

	GuiStyle style;

	sf::Vector2f dimensions;

	int padding;

public:
	std::vector<GuiEntry> entries;
	bool visible;

	Gui(sf::Vector2f dimensions, int padding, bool horizontal,
		const GuiStyle& style, std::vector<std::pair<std::string, std::string>> entries);

	sf::Vector2f getSize();

	// Return the entry that the mouse is hovering over.
	// Returns -1 if the mouse is outside of the Gui
	int getEntry(const sf::Vector2f mousePos);

	// Change the text of an entry
	void setEntryText(int entry, std::string text);

	// Change the entry dimension
	void setDimensions(sf::Vector2f dimensions);

	// Draw the menu
	virtual void draw(sf::RenderTarget& target, sf::RenderStates states) const;

	void show();

	void hide();

	// Highlights an entry of the menu
	void highlight(const int entry);

	// Return the message bound to the entry
	std::string activate(const int entry);
	std::string activate(const sf::Vector2f mousePos);
};



#endif // GUI_H
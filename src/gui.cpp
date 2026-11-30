#include "gui.h"

GuiStyle::GuiStyle(sf::Font* font, float borderSize, sf::Color bodyCol, 
	sf::Color borderCol, sf::Color textCol, sf::Color bodyHighlightCol, 
	sf::Color borderHighlightCol, sf::Color textHighlightCol)
	: bodyCol(bodyCol), bodyHighlightCol(bodyHighlightCol),
	borderCol(borderCol), borderHighlightCol(borderHighlightCol),
	textCol(textCol), textHighlightCol(textHighlightCol),
	font(font), borderSize(borderSize) {}

GuiStyle::GuiStyle()
	: font(nullptr), borderSize(0) {}

GuiEntry::GuiEntry(const std::string& message, sf::RectangleShape shape, sf::Text text)
	: shape(shape), message(message), text(text) {}

Gui::Gui(sf::Vector2f dimensions, int padding, bool horizontal, const GuiStyle& style,
	std::vector<std::pair<std::string, std::string>> entryLabels)
	: horizontal(horizontal), style(style), dimensions(dimensions),
	padding(padding), visible(false) {
	
	// Construct the background shape
	sf::RectangleShape shape;
	shape.setSize(dimensions);
	shape.setFillColor(style.bodyCol);
	shape.setOutlineThickness(-style.borderSize);
	shape.setOutlineColor(style.borderCol);

	// Construct each gui entry
	for (const auto& entry : entryLabels) {
		// Construct the text
		sf::Text text(
			*style.font,
			entry.first,
			static_cast<unsigned int>(dimensions.y - style.borderSize - padding)
		);
		text.setFillColor(style.textCol);

		entries.emplace_back(entry.second, shape, std::move(text));
	}

	layoutEntries();
}

void Gui::layoutEntries() {
	sf::Vector2f offset(0.0f, 0.0f);
	for (auto& entry : entries) {
		entry.shape.setPosition(offset);
		entry.text.setPosition(offset);

		if (horizontal) offset.x += dimensions.x;
		else offset.y += dimensions.y;
	}
}

sf::Vector2f Gui::getSize() const {
	return sf::Vector2f(dimensions.x, dimensions.y * entries.size());
}

int Gui::getEntry(const sf::Vector2f mousePos) const
{
	/* If there are no entries then outside the menu */
	if (entries.size() == 0) return -1;
	if (!visible) return -1;

	/* The mouse position in the Gui's own coordinates (undo its position and origin) */
	const sf::Vector2f local = getInverseTransform().transformPoint(mousePos);

	for (int i = 0; i < int(entries.size()); ++i)  {
		/* ... and relative to the entry */
		const sf::Vector2f point = local - entries[i].shape.getPosition();

		if (point.x < 0 || point.x > dimensions.x) continue;
		if (point.y < 0 || point.y > dimensions.y) continue;
		return i;
	}

	return -1;
}

void Gui::setEntryText(int entry, const std::string& text) {
	if (entry >= int(entries.size()) || entry < 0) return;
	entries[entry].text.setString(text);
}

void Gui::setDimensions(sf::Vector2f size) {
	dimensions = size;
	for (auto& entry : entries) {
		entry.shape.setSize(size);
		entry.text.setCharacterSize(static_cast<unsigned int>(size.y - style.borderSize - padding));
	}
	layoutEntries();
}

void Gui::draw(sf::RenderTarget & target, sf::RenderStates states) const {
	if (!visible) return;

	// Draw each entry of the menu, moved by the Gui's position and origin
	states.transform *= getTransform();
	for (const auto& entry : entries) {
		target.draw(entry.shape, states);
		target.draw(entry.text, states);
	}
}

void Gui::show() {
	visible = true;
}

void Gui::hide() {
	visible = false;
}

void Gui::highlight(const int entry) {
	for (int i = 0; i < int(entries.size()); ++i) {
		if (i == entry) {
			entries[i].shape.setFillColor(style.bodyHighlightCol);
			entries[i].shape.setOutlineColor(style.borderHighlightCol);
			entries[i].text.setFillColor(style.textHighlightCol);
		}
		else {
			entries[i].shape.setFillColor(style.bodyCol);
			entries[i].shape.setOutlineColor(style.borderCol);
			entries[i].text.setFillColor(style.textCol);
		}
	}
}

std::optional<std::string> Gui::activate(const int entry) const {
	if (entry < 0 || entry >= int(entries.size())) return std::nullopt;   // e.g. -1 = mouse not over any entry
	return entries[entry].message;
}

std::optional<std::string> Gui::activate(const sf::Vector2f mousePos) const {
	int entry = getEntry(mousePos);
	return activate(entry);
}

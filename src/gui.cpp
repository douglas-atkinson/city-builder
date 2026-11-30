#include <algorithm>
#include <cmath>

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
	padding(padding), visible(false), visibleEntries(int(entryLabels.size())) {
	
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
	return sf::Vector2f(dimensions.x, dimensions.y * visibleEntries);
}

void Gui::setVisibleEntries(int count) {
	visibleEntries = std::clamp(count, 0, int(entries.size()));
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
	for (int i = 0; i < visibleEntries; ++i) {
		target.draw(entries[i].shape, states);
		target.draw(entries[i].text, states);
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

/* --- DemandMeters --- */

/* Panel layout, in pixels */
static constexpr float meterPanelWidth = 54.0f;
static constexpr float meterPanelHeight = 82.0f;
static constexpr float meterBarWidth = 10.0f;
static constexpr float meterBarSpacing = 16.0f;    // from one bar's left edge to the next
static constexpr float meterFirstBarX = 8.0f;
static constexpr float meterMiddleY = 34.0f;       // the zero line
static constexpr float meterMaxBarHeight = 28.0f;  // a value of 1 (or -1)
static constexpr float meterLabelY = 66.0f;

static const sf::Color meterColours[3] = {
	sf::Color(0x30, 0xc0, 0x30),   // R: green
	sf::Color(0x30, 0x80, 0xff),   // C: blue
	sf::Color(0xe0, 0xc0, 0x20)    // I: yellow
};

DemandMeters::DemandMeters(const sf::Font& font) {
	const char* const names[3] = { "R", "C", "I" };
	for (int i = 0; i < 3; ++i) {
		sf::Text label(font, names[i], 12);
		label.setFillColor(sf::Color::White);
		label.setPosition({ meterFirstBarX + i * meterBarSpacing, meterLabelY });
		labels.push_back(label);
	}
}

void DemandMeters::setValues(double residential, double commercial, double industrial) {
	values[0] = std::clamp(residential, -1.0, 1.0);
	values[1] = std::clamp(commercial, -1.0, 1.0);
	values[2] = std::clamp(industrial, -1.0, 1.0);
}

sf::Vector2f DemandMeters::getSize() const {
	return { meterPanelWidth, meterPanelHeight };
}

void DemandMeters::draw(sf::RenderTarget& target, sf::RenderStates states) const {
	states.transform *= getTransform();

	/* Dark, see-through panel */
	sf::RectangleShape panel(getSize());
	panel.setFillColor(sf::Color(0x00, 0x00, 0x00, 0x90));
	target.draw(panel, states);

	/* The zero line */
	sf::RectangleShape middle({ meterPanelWidth - 8.0f, 1.0f });
	middle.setPosition({ 4.0f, meterMiddleY });
	middle.setFillColor(sf::Color(0xc0, 0xc0, 0xc0));
	target.draw(middle, states);

	/* The bars: up from the line for positive values, down for negative */
	for (int i = 0; i < 3; ++i) {
		const float height = float(values[i]) * meterMaxBarHeight;
		sf::RectangleShape bar({ meterBarWidth, std::abs(height) });
		bar.setPosition({ meterFirstBarX + i * meterBarSpacing, height > 0 ? meterMiddleY - height : meterMiddleY + 1.0f });
		bar.setFillColor(meterColours[i]);
		target.draw(bar, states);
		target.draw(labels[i], states);
	}
}

#include "Slider.h"
#include "../../Minecraft.h"
#include "../Font.h"
#include "../../renderer/Textures.h"
#include "../Screen.h"
#include "../../../util/Mth.h"
#include <algorithm>
#include <assert.h>
Slider::Slider(Minecraft* minecraft, const Options::Option* option,  float progressMin, float progressMax)
: sliderType(SliderProgress), mouseDownOnElement(false), option(option), numSteps(0), progressMin(progressMin), progressMax(progressMax) {
	if(option != NULL) {
		percentage = (minecraft->options.getProgressValue(option) - progressMin) / (progressMax - progressMin);
	}
}

Slider::Slider(Minecraft* minecraft, const Options::Option* option, const std::vector<int>& stepVec )
: sliderType(SliderStep),
  curStepValue(0),
  curStep(0),
  sliderSteps(stepVec),
  mouseDownOnElement(false),
  option(option),
  percentage(0),
  progressMin(0.0f),
  progressMax(1.0) {
	assert(stepVec.size() > 1);
	numSteps = sliderSteps.size();
	if(option != NULL) {
		curStepValue = minecraft->options.getIntValue(option);
		std::vector<int>::iterator currentItem = std::find(sliderSteps.begin(), sliderSteps.end(), curStepValue);
		if(currentItem != sliderSteps.end()) {
			curStep = (int)(currentItem - sliderSteps.begin());
			percentage = float(curStep) / (numSteps - 1);
		}
	}
}

// Same look as the text fields and switches: dark track, green filled part, light knob
void Slider::render( Minecraft* minecraft, int xm, int ym ) {
	const int h = height;
	const int kw = 8;                                  // knob width
	const int start = x + kw / 2, end = x + width - kw / 2;
	const int travel = end - start;
	const int knobCenter = start + (int)(percentage * travel);

	minecraft->textures->loadAndBindTexture("gui/touchgui.png");
	glColor4f2(1, 1, 1, 1);
	blit(x, y + 4, 66, 0, width, h - 8, 66, 26);       // track (thin)

	if (knobCenter > x + 2)
		fill(x + 2, y + 6, knobCenter, y + h - 6, 0xff3f9a3f); // filled part
	if (sliderType == SliderStep && numSteps > 1) {
		for (int a = 0; a < numSteps; ++a) {
			int tx = start + a * travel / (numSteps - 1);
			fill(tx, y + 5, tx + 1, y + h - 5, 0x90ffffff);
		}
	}

	minecraft->textures->loadAndBindTexture("gui/touchgui.png");
	glColor4f2(1, 1, 1, 1);
	blit(knobCenter - kw / 2, y + 1, 0, 0, kw, h - 2, 66, 26); // knob
	if (sliderType == SliderStep && !stepLabels.empty() && numSteps > 1) {
		int s = (int)(percentage * (numSteps - 1) + 0.5f);
		if (s < 0) s = 0;
		if (s >= (int)stepLabels.size()) s = (int)stepLabels.size() - 1;
		const std::string& t = stepLabels[s];
		float tx = x + (width - minecraft->font->width(t)) / 2.0f;
		minecraft->font->draw(t, tx, (float)(y + (h - 8) / 2), 0xffffffff, true);
	}
}

void Slider::mouseClicked( Minecraft* minecraft, int x, int y, int buttonNum ) {
	if(pointInside(x, y)) {
		mouseDownOnElement = true;
		updateFromMouse(minecraft, x);
	}
}

void Slider::mouseReleased( Minecraft* minecraft, int x, int y, int buttonNum ) {
	mouseDownOnElement = false;
	if(sliderType == SliderStep) {
		curStep = Mth::floor((percentage * (numSteps-1) + 0.5f));
		curStepValue = sliderSteps[Mth::Min(curStep, numSteps-1)];
		percentage = float(curStep) / (numSteps - 1);
		setOption(minecraft);
	}
}

void Slider::tick(Minecraft* minecraft) {
	if(minecraft->screen != NULL) {
		int xm = Mouse::getX();
		int ym = Mouse::getY();
		minecraft->screen->toGUICoordinate(xm, ym);
		if(mouseDownOnElement) {
			updateFromMouse(minecraft, xm);
		}
	}
}

void Slider::updateFromMouse( Minecraft* minecraft, int xm ) {
	const int kw = 8;
	const int travel = width - kw;
	if (travel <= 0) return;
	percentage = Mth::clamp(float(xm - (x + kw / 2)) / float(travel), 0.0f, 1.0f);
	if (sliderType == SliderStep && numSteps > 1) {
		// the knob follows the mouse, the value snaps to the closest step on release
		return;
	}
	setOption(minecraft);
}

void Slider::setOption( Minecraft* minecraft ) {
	if(option != NULL) {
		if(sliderType == SliderStep) {
			if(minecraft->options.getIntValue(option) != curStepValue) {
				minecraft->options.set(option, curStepValue);
			}
		} else {
			if(minecraft->options.getProgressValue(option) != percentage * (progressMax - progressMin) + progressMin) {
				minecraft->options.set(option, percentage *  (progressMax - progressMin) + progressMin);
			}
		}
	}
}

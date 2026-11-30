#include "AboutPane.h"
#include "OptionsGroup.h"
#include "GuiElement.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../../locale/I18n.h"
#include "../../gamespace/Gamespace.h"

namespace {

/** One line of text (cut to fit the pane) */
class AboutLine: public GuiElement
{
public:
	AboutLine(const std::string& text, int color) : GuiElement(false, true, 0, 0, 100, 10), text(text), color(color) {}
	virtual void render(Minecraft* minecraft, int xm, int ym) {
		std::string t = text;
		while (t.length() > 1 && minecraft->font->width(t) > width - 4)
			t.erase(t.length() - 1);
		minecraft->font->draw(t, (float)x, (float)y + 1, color, false);
	}
private:
	std::string text;
	int color;
};

}

AboutPane::AboutPane(Minecraft* minecraft)
{
	OptionsGroup& group = createOptionsGroup("about.title");
	std::string build;
#ifdef _DEBUG
	build = "Debug";
#else
	build = "Release";
#endif
	group.addChild(new AboutLine(I18n::get("about.name"), 0xffffffff));
	group.addChild(new AboutLine(I18n::get("about.version") + " 0.6.2 (" + build + ")", 0xffcccccc));
	group.addChild(new AboutLine("", 0));
	group.addChild(new AboutLine(I18n::get("about.original"), 0xffcccccc));
	group.addChild(new AboutLine(I18n::get("about.port"), 0xffcccccc));
	group.addChild(new AboutLine(I18n::get("about.features"), 0xffcccccc));
	group.addChild(new AboutLine("", 0));
	group.addChild(new AboutLine("Gamespace: gamespace.gt.tc", 0xff90d0ff));
	if (Gamespace::get().loggedIn())
		group.addChild(new AboutLine(I18n::get("about.account") + " " + Gamespace::get().user(), 0xffffd060));
	group.addChild(new AboutLine(I18n::get("about.files"), 0xff909090));
}

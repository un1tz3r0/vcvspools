#include "Panel.hpp"
#include "Layout.hpp"

using namespace spindles::layout;

namespace spindles::panel {

namespace {

struct Ink { NVGcolor text, sub, rule; };
Ink ink() {
	return settings::preferDarkPanels ? Ink{nvgRGB(0xee, 0xf0, 0xf4), nvgRGB(0xa9, 0xad, 0xb8), nvgRGB(0x44, 0x47, 0x4e)}
		: Ink{nvgRGB(0x1c, 0x1c, 0x1e), nvgRGB(0x55, 0x57, 0x5c), nvgRGB(0xc4, 0xc4, 0xc0)};
}
const NVGcolor kBoxInk = nvgRGB(0xf2, 0xf2, 0xf2);

std::shared_ptr<window::Font> font() { return APP->window->loadFont(asset::system("res/fonts/Nunito-Bold.ttf")); }

void shadow(NVGcontext* vg, float x, float y, float w, float h, float r, float blur, float alpha) {
	nvgBeginPath(vg);
	nvgRect(vg, x - blur * 2, y - blur * 2 + 2, w + blur * 4, h + blur * 4);
	nvgFillPaint(vg, nvgBoxGradient(vg, x, y + 1.5f, w, h, r, blur * 2, nvgRGBAf(0, 0, 0, alpha), nvgRGBAf(0, 0, 0, 0)));
	nvgFill(vg);
}

void label(NVGcontext* vg, float x, float y, const char* s, NVGcolor c, int align = NVG_ALIGN_CENTER, float size = 11, bool bold = true) {
	nvgFontSize(vg, size);
	nvgTextLetterSpacing(vg, bold ? 0.3f : 0.f);
	nvgTextAlign(vg, align | NVG_ALIGN_BASELINE);
	nvgFillColor(vg, c);
	nvgText(vg, x, y, s, nullptr);
}

void line(NVGcontext* vg, float x, float y0, float y1, NVGcolor c) {
	nvgBeginPath(vg);
	nvgMoveTo(vg, x, y0);
	nvgLineTo(vg, x, y1);
	nvgStrokeColor(vg, c);
	nvgStrokeWidth(vg, 0.8f);
	nvgStroke(vg);
}

}

Background::Background() { box.size = Vec(kWidth, kHeight); }

void Background::draw(const DrawArgs& args) {
	NVGcontext* vg = args.vg;
	const bool dark = settings::preferDarkPanels;
	const Ink k = ink();
	nvgBeginPath(vg);
	nvgRect(vg, 0, 0, kWidth, kHeight);
	nvgFillColor(vg, dark ? nvgRGB(0x2a, 0x2c, 0x31) : nvgRGB(0xee, 0xee, 0xec));
	nvgFill(vg);
	shadow(vg, kScreenL, kScreenT, kScreenR - kScreenL, kScreenB - kScreenT, 8, 2, dark ? 0.55f : 0.28f);
	shadow(vg, kOutBoxL, kOutBoxT, kOutBoxR - kOutBoxL, kOutBoxB - kOutBoxT, 7, 2, dark ? 0.55f : 0.28f);
	nvgBeginPath(vg);
	nvgRoundedRect(vg, kOutBoxL, kOutBoxT, kOutBoxR - kOutBoxL, kOutBoxB - kOutBoxT, 7);
	nvgFillColor(vg, dark ? nvgRGB(0x14, 0x15, 0x18) : nvgRGB(0x1a, 0x1a, 0x1c));
	nvgFill(vg);

	// knob-to-jack ties for the controls that belong together
	line(vg, kPlayX, kKnobY + 16, kLabel2Y - 11, k.sub);
	for (int i = 0; i < 4; i++) line(vg, cvKnobX(i), kKnobY + 13, kLabel2Y - 11, k.sub);

	std::shared_ptr<window::Font> f = font();
	if (!f) return;
	nvgFontFaceId(vg, f->handle);
	label(vg, 20, 22, "SPINDLES", k.text, NVG_ALIGN_LEFT, 17);
	label(vg, kWidth - 20, 22, "un1tz3r0", k.sub, NVG_ALIGN_RIGHT, 11, false);
	const char* top[4] = {"VOLUME", "PITCH", "FILTER", "RES"};
	const char* bottom[4] = {"V/OCT", "GATE", "CLOCK", "RESET"};
	for (int i = 0; i < 4; i++) {
		label(vg, kSliceX[i], kLabel1Y, top[i], k.text);
		label(vg, kSliceX[i], kLabel2Y, bottom[i], k.text);
	}
	label(vg, kPlayX, kLabel1Y, "PLAY", k.text);
	label(vg, kPlayX, kLabel2Y, "RUN", k.text);
	const char* cv[4] = {"P.MOD", "START", "MULT", "LENGTH"};
	for (int i = 0; i < 4; i++) {
		label(vg, kCvX[i], kLabel1Y, cv[i], k.text);
		label(vg, cvKnobX(i), kLabel2Y, cv[i], k.text);
	}
	const char* outTop[3] = {"CLOCK", "RESET", "RUN"};
	for (int i = 0; i < 3; i++) label(vg, outX(i), kLabel1Y, outTop[i], kBoxInk);
	label(vg, outX(3), kLabel1Y, "SOURCE", kBoxInk);
	const char* outBottom[4] = {"L", "R", "SLICE", "TRIG"};
	for (int i = 0; i < 4; i++) label(vg, outX(i), kLabel2Y, outBottom[i], kBoxInk);
}

Knob::Knob() {
	minAngle = -0.83f * float(M_PI);
	maxAngle = 0.83f * float(M_PI);
	setRadius(14);
}

void Knob::setRadius(float r) {
	radius = r;
	box.size = Vec(2 * r + 6, 2 * r + 6);
}

void Knob::draw(const DrawArgs& args) {
	NVGcontext* vg = args.vg;
	const Vec c = box.size.div(2);
	const float r = radius, rc = r * 0.66f;
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y + 1.5f, r + 2.5f);
	nvgFillPaint(vg, nvgRadialGradient(vg, c.x, c.y + 1.5f, r * 0.8f, r + 2.5f, nvgRGBAf(0, 0, 0, 0.45f), nvgRGBAf(0, 0, 0, 0)));
	nvgFill(vg);
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y, r);
	nvgFillPaint(vg, nvgLinearGradient(vg, 0, c.y - r, 0, c.y + r, nvgRGB(0x3b, 0x3b, 0x3e), nvgRGB(0x18, 0x18, 0x1a)));
	nvgFill(vg);
	nvgBeginPath(vg);
	for (int i = 0; i < 24; i++) {
		const float a = float(i) / 24 * 2 * float(M_PI);
		nvgMoveTo(vg, c.x + std::cos(a) * (r - 1), c.y + std::sin(a) * (r - 1));
		nvgLineTo(vg, c.x + std::cos(a) * r * 0.8f, c.y + std::sin(a) * r * 0.8f);
	}
	nvgStrokeColor(vg, nvgRGB(0x4a, 0x4a, 0x4e));
	nvgStrokeWidth(vg, 1);
	nvgStroke(vg);
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y, rc);
	nvgFillPaint(vg, nvgRadialGradient(vg, c.x - rc * 0.1f, c.y - rc * 0.24f, 0, rc * 1.4f, nvgRGB(0xff, 0xff, 0xff), nvgRGB(0xdc, 0xdc, 0xdc)));
	nvgFill(vg);
	ParamQuantity* q = getParamQuantity();
	const float a = minAngle + (q ? q->getScaledValue() : 0.5f) * (maxAngle - minAngle) - float(M_PI) / 2;
	nvgBeginPath(vg);
	nvgMoveTo(vg, c.x + std::cos(a) * r * 0.62f, c.y + std::sin(a) * r * 0.62f);
	nvgLineTo(vg, c.x + std::cos(a) * (r - 1.2f), c.y + std::sin(a) * (r - 1.2f));
	nvgStrokeColor(vg, nvgRGB(0xff, 0xff, 0xff));
	nvgStrokeWidth(vg, r > 12 ? 2.4f : 2.f);
	nvgLineCap(vg, NVG_ROUND);
	nvgStroke(vg);
}

Slide::Slide() { box.size = Vec(44, 26); }

void Slide::draw(const DrawArgs& args) {
	NVGcontext* vg = args.vg;
	ParamQuantity* q = getParamQuantity();
	const bool up = q && q->getValue() > 0.5f;
	nvgBeginPath(vg);
	nvgRoundedRect(vg, 0, 1, 9, 24, 3);
	nvgFillColor(vg, nvgRGB(0x12, 0x12, 0x14));
	nvgFill(vg);
	nvgBeginPath(vg);
	nvgRoundedRect(vg, 1, up ? 2 : 13, 7, 11, 2);
	nvgFillPaint(vg, nvgLinearGradient(vg, 0, up ? 2 : 13, 0, up ? 13 : 24, nvgRGB(0xfa, 0xfa, 0xfa), nvgRGB(0xb9, 0xb9, 0xb9)));
	nvgFill(vg);
	std::shared_ptr<window::Font> f = font();
	if (!f) return;
	nvgFontFaceId(vg, f->handle);
	const NVGcolor c = onDark ? kBoxInk : ink().text;
	for (int i = 0; i < 2; i++) {
		const bool on = (i == 0) == up;
		nvgFillColor(vg, on ? c : nvgTransRGBAf(c, 0.75f));
		label(vg, 13, i ? 23.5f : 10.5f, labels[i], on ? c : nvgTransRGBAf(c, 0.75f), NVG_ALIGN_LEFT, 11, on);
	}
}

PlayButton::PlayButton() {
	momentary = true;
	box.size = Vec(28, 28);
}

void PlayButton::draw(const DrawArgs& args) {
	NVGcontext* vg = args.vg;
	const Vec c = box.size.div(2);
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y + 1, 13.5f);
	nvgFillPaint(vg, nvgRadialGradient(vg, c.x, c.y + 1, 10, 14, nvgRGBAf(0, 0, 0, 0.4f), nvgRGBAf(0, 0, 0, 0)));
	nvgFill(vg);
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y, 13);
	nvgFillColor(vg, settings::preferDarkPanels ? nvgRGB(0x1c, 0x1d, 0x21) : nvgRGB(0xc9, 0xc9, 0xc5));
	nvgFill(vg);
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y, 10);
	nvgFillColor(vg, nvgRGB(0x5a, 0x1e, 0x22));
	nvgFill(vg);
}

void PlayButton::drawLayer(const DrawArgs& args, int layer) {
	Switch::drawLayer(args, layer);
	if (layer != 1) return;
	NVGcontext* vg = args.vg;
	const Vec c = box.size.div(2);
	const float lit = module ? module->lights[lightId].getBrightness() : 0.f;
	nvgBeginPath(vg);
	nvgCircle(vg, c.x, c.y, 10);
	nvgFillColor(vg, nvgRGBAf(0.86f, 0.13f, 0.18f, lit));
	nvgFill(vg);
	nvgBeginPath(vg);
	nvgMoveTo(vg, c.x - 3.5f, c.y - 5);
	nvgLineTo(vg, c.x - 3.5f, c.y + 5);
	nvgLineTo(vg, c.x + 5, c.y);
	nvgClosePath(vg);
	nvgFillColor(vg, nvgRGB(0xff, 0xff, 0xff));
	nvgFill(vg);
}

}

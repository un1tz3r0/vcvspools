#include "Screen.hpp"
#include "core/spindles/fit.hpp"

// The file browser that replaces the main view while LOAD is on (DESIGN §18.10).
namespace spindles::screen {

namespace {

constexpr float kTreeW = 196, kTreeRow = 19, kListRow = 25, kThumbW = Preview::kColumns;

// Rows scrolled by one notch of the wheel, keeping `first` inside the list.
float scrolled(float first, float dy, int rows, int visible) {
	return clamp(first + (dy > 0 ? -3.f : 3.f), 0.f, float(std::max(0, rows - visible)));
}

void scrollbar(const Ctx& c, math::Rect r, float first, int rows, int visible) {
	if (rows <= visible) return;
	const float h = r.size.y * visible / rows, y = r.pos.y + (r.size.y - h) * first / float(rows - visible);
	c.rect(r.getRight() - 4, y, 3, h, pal().faint, 1.5f);
}

void triangle(const Ctx& c, float x, float y, bool open, NVGcolor col) {
	nvgBeginPath(c.vg);
	if (open) {
		nvgMoveTo(c.vg, x - 3.5f, y - 2);
		nvgLineTo(c.vg, x + 3.5f, y - 2);
		nvgLineTo(c.vg, x, y + 2.5f);
	}
	else {
		nvgMoveTo(c.vg, x - 2, y - 3.5f);
		nvgLineTo(c.vg, x + 2.5f, y);
		nvgLineTo(c.vg, x - 2, y + 3.5f);
	}
	nvgClosePath(c.vg);
	nvgFillColor(c.vg, col);
	nvgFill(c.vg);
}

// A small label: on a light chip, on the accent, or outlined in the second accent.
enum class Chip { Light, Accent, Outline };
float chip(const Ctx& c, float x, float y, const std::string& s, Chip style) {
	const Palette& p = pal();
	const float w = c.width(s, 12) + 10;
	if (style == Chip::Outline) c.outline(x + 0.5f, y + 0.5f, w - 1, 15, p.alt, 1, 3);
	else c.rect(x, y, w, 16, style == Chip::Light ? p.ink : p.on, 3);
	const NVGcolor ink = style == Chip::Light ? p.bg : style == Chip::Accent ? p.onInk : p.alt;
	c.text(x + w / 2, y + 12, s, ink, 12, NVG_ALIGN_CENTER);
	return w;
}

std::string folderTitle(const std::string& dir) {
	if (dir.empty()) return "choose a folder";
	const std::string parent = system::getDirectory(dir), name = system::getFilename(dir);
	const std::string up = parent == dir ? "" : system::getFilename(parent);
	return up.empty() || name.empty() ? (name.empty() ? dir : name) : up + " / " + name;
}

struct Toolbar : Element {
	math::Rect save, saveAs;
	explicit Toolbar(math::Rect area) {
		r = area;
		saveAs = math::Rect(Vec(r.getRight() - 76, r.pos.y), Vec(76, r.size.y));
		save = math::Rect(Vec(saveAs.pos.x - 52, r.pos.y), Vec(46, r.size.y));
	}

	void draw(const Ctx& c) override {
		const Palette& p = pal();
		Browser& b = c.module->browser;
		const float y = r.pos.y + 14;
		std::string title = folderTitle(b.dir);
		if (title.size() > 30) title = "…" + title.substr(title.size() - 29);
		c.text(r.pos.x + 2, y, title, p.ink, 13);
		if (auto l = b.listing()) {
			const size_t n = l->files.size();
			const std::string count = string::f("%zu%s loop%s", n, l->more ? "+" : "", n == 1 ? "" : "s");
			c.text(r.pos.x + 22 + c.width(title, 13), y, l->dir == b.dir ? count : "listing…", p.dim, 12);
		}
		c.text(save.pos.x - 6, y, "SAVE POINTS", p.dim, 11, NVG_ALIGN_RIGHT);
		const bool on = c.module->savePoints;
		c.rect(save.pos.x, save.pos.y, save.size.x, save.size.y, on ? p.on : p.tab, 3);
		c.text(save.pos.x + save.size.x / 2, y, on ? "ON" : "OFF", on ? p.onInk : p.ink, 13, NVG_ALIGN_CENTER);
		const bool can = c.m && c.m->loaded;
		c.rect(saveAs.pos.x, saveAs.pos.y, saveAs.size.x, saveAs.size.y, p.tab, 3);
		c.text(saveAs.pos.x + saveAs.size.x / 2, y, "SAVE AS", can ? p.ink : p.faint, 13, NVG_ALIGN_CENTER);
	}

	bool press(const Ctx& c, Vec pos, int button, int) override {
		if (button != GLFW_MOUSE_BUTTON_LEFT) return false;
		if (save.contains(pos)) c.module->savePoints = !c.module->savePoints;
		else if (saveAs.contains(pos)) chooseExport(c.module);
		else return false;
		return true;
	}
};

std::unique_ptr<Spin> depthSpin(math::Rect area) {
	auto s = std::make_unique<Spin>();
	s->r = area;
	s->label = "DEPTH";
	s->labelW = 42;
	s->always = true;
	s->value = [](const Ctx& c) { return std::to_string(c.module->browser.depth); };
	s->changed = [](const Ctx& c) { return c.module->browser.depth != 0; };
	s->step = [](const Ctx& c, int d, bool) {
		Browser& b = c.module->browser;
		b.depth = clamp(b.depth + d, 0, 4);
	};
	s->reset = [](const Ctx& c) { c.module->browser.depth = 0; };
	return s;
}

struct Tree : Element {
	explicit Tree(math::Rect area) { r = area; }
	int visible() const { return int(r.size.y / kTreeRow); }

	void draw(const Ctx& c) override {
		const Palette& p = pal();
		Browser& b = c.module->browser;
		const auto rows = b.rows();
		c.rect(r.pos.x, r.pos.y, r.size.x, r.size.y, p.lane, 3);
		b.treeScroll = clamp(b.treeScroll, 0.f, float(std::max(0, int(rows.size()) - visible())));
		nvgSave(c.vg);
		nvgScissor(c.vg, r.pos.x, r.pos.y, r.size.x, r.size.y);
		for (int i = 0; i < visible() && i + int(b.treeScroll) < int(rows.size()); i++) {
			const TreeRow& row = rows[size_t(i + int(b.treeScroll))];
			const float y = r.pos.y + 2 + i * kTreeRow, x = r.pos.x + 12 + row.depth * 14;
			const bool sel = row.path == b.dir;
			if (sel) c.rect(r.pos.x + 2, y, r.size.x - 8, kTreeRow - 1, p.on, 3);
			const NVGcolor ink = sel ? p.onInk : p.ink;
			if (row.open && !row.listed) c.text(x, y + 13, "…", p.dim, 11, NVG_ALIGN_CENTER);
			else triangle(c, x, y + 9, row.open, sel ? p.onInk : p.dim);
			c.text(x + 10, y + 14, row.name, ink, 13);
		}
		nvgRestore(c.vg);
		scrollbar(c, r, b.treeScroll, int(rows.size()), visible());
	}

	const TreeRow* rowAt(const Ctx& c, Vec pos, std::vector<TreeRow>& rows, float* x) const {
		Browser& b = c.module->browser;
		rows = b.rows();
		const int i = int((pos.y - r.pos.y - 2) / kTreeRow) + int(b.treeScroll);
		if (i < 0 || i >= int(rows.size())) return nullptr;
		*x = r.pos.x + 12 + rows[size_t(i)].depth * 14;
		return &rows[size_t(i)];
	}

	bool press(const Ctx& c, Vec pos, int button, int) override {
		if (button != GLFW_MOUSE_BUTTON_LEFT) return true;
		std::vector<TreeRow> rows;
		float x;
		if (const TreeRow* row = rowAt(c, pos, rows, &x)) {
			if (pos.x < x + 8) c.module->browser.toggle(row->path);
			else c.module->browser.select(row->path);
		}
		return true;
	}

	void doubleClick(const Ctx& c, Vec pos) override {
		std::vector<TreeRow> rows;
		float x;
		if (const TreeRow* row = rowAt(c, pos, rows, &x))
			if (pos.x >= x + 8) c.module->browser.toggle(row->path);
	}

	bool scroll(const Ctx& c, Vec, float dy, int) override {
		Browser& b = c.module->browser;
		b.treeScroll = scrolled(b.treeScroll, dy, int(b.rows().size()), visible());
		return true;
	}
};

struct List : Element {
	explicit List(math::Rect area) { r = area; }
	int visible() const { return int((r.size.y - 14) / kListRow); }

	// "2 bars · 165.0": from the file's own tempo, else fitted to the loop's BPM range.
	static std::string length(const Ctx& c, const Preview& pv) {
		if (pv.seconds <= 0) return "";
		const LoopSettings& s = c.m->s;
		const int bars = pv.fileBpm > 0 ? barsFromTempo(pv.seconds, pv.fileBpm, pv.beatsPerBar) : fitBars(pv.seconds, pv.beatsPerBar, s.bpmMin, s.bpmMax).bars;
		const double bpm = bpmFor(pv.seconds, bars, pv.beatsPerBar);
		return string::f("%d bar%s · %.1f", bars, bars == 1 ? "" : "s", bpm);
	}

	void thumbnail(const Ctx& c, float x, float y, const Preview* pv) const {
		const Palette& p = pal();
		const float mid = y + 9.5f, amp = 9;
		if (!pv || pv->columns.empty()) {
			c.rect(x, mid - 0.5f, kThumbW, 1, p.faint);
			return;
		}
		for (size_t i = 0; i < pv->columns.size(); i++) {
			const Preview::Column& col = pv->columns[i];
			const float hi = col.hi / 127.f, lo = col.lo / 127.f;
			c.rect(x + float(i), mid - hi * amp, 1.05f, std::max(1.f, (hi - lo) * amp), nvgRGB(col.r, col.g, col.b));
		}
	}

	void draw(const Ctx& c) override {
		const Palette& p = pal();
		Browser& b = c.module->browser;
		const auto l = b.listing();
		const std::string loaded = c.m && c.m->loaded ? c.m->loaded->path : "", previewing = c.module->previewPath();
		const auto pm = c.module->previewOn ? c.module->previewModel() : nullptr;
		auto hint = [&](const std::string& s) { c.text(r.pos.x + r.size.x / 2, r.getBottom() - 3, s, p.dim, 11, NVG_ALIGN_CENTER); };
		if (!l || l->dir != b.dir) {
			c.text(r.pos.x + 12, r.pos.y + 18, b.dir.empty() ? "Pick a folder on the left." : "listing…", p.dim, 13);
			return;
		}
		if (l->files.empty()) {
			c.text(r.pos.x + 12, r.pos.y + 18, l->depth ? "No loops here or in its subfolders." : "No loops here. Raise DEPTH to look in subfolders.", p.dim, 13);
			return;
		}
		const int n = int(l->files.size()) + (l->more ? 1 : 0);
		b.listScroll = clamp(b.listScroll, 0.f, float(std::max(0, n - visible())));
		for (int i = 0; i < visible() && i + int(b.listScroll) < n; i++) {
			const size_t k = size_t(i + int(b.listScroll));
			const float y = r.pos.y + i * kListRow, x = r.pos.x;
			c.rect(x, y, r.size.x - 6, kListRow - 2, p.lane, 3);
			if (k >= l->files.size()) {
				c.text(x + 10, y + 16, "more than 2000 loops: pick a smaller folder or lower DEPTH", p.dim, 12);
				continue;
			}
			const FileEntry& f = l->files[k];
			const bool playing = f.path == previewing;
			if (playing || f.path == c.module->listPick) c.outline(x + 0.5f, y + 0.5f, r.size.x - 7, kListRow - 3, p.on, 1.5f, 3);
			const auto pv = b.preview(f.path);
			thumbnail(c, x + 4, y + 2, pv.get());
			if (playing && pm && pm->loaded && pm->loaded->path == f.path && c.module->playFrame >= 0) {
				const float px = x + 4 + float(c.module->playFrame / double(std::max<size_t>(1, pm->loaded->loop->frames))) * kThumbW;
				c.rect(px, y + 1, 1.5f, kListRow - 4, p.ink);
			}
			if (playing) chip(c, x + 4, y + 3.5f, pm && pm->loaded && pm->loaded->path == f.path ? "PREVIEW" : "PREVIEW…", Chip::Accent);
			else if (f.path == loaded) chip(c, x + 4, y + 3.5f, "LOADED", Chip::Light);

			float nx = x + kThumbW + 14;
			const float right = r.getRight() - 14;
			const std::string len = pv ? length(c, *pv) : "";
			std::string badge = l->sidecar[k] ? "JSON" : l->source[k] == SliceSource::Rex ? "REX" : l->source[k] == SliceSource::Acid ? "ACID" : "";
			const float lenW = 112, badgeX = right - lenW - (badge.empty() ? 0 : c.width(badge, 12) + 18);
			nvgSave(c.vg);
			nvgScissor(c.vg, nx, y, badgeX - nx - 6, kListRow);
			if (!f.rel.empty()) {
				c.text(nx, y + 16.5f, f.rel, p.dim, 13);
				nx += c.width(f.rel, 13);
			}
			c.text(nx, y + 16.5f, f.name, p.ink, 13);
			nvgRestore(c.vg);
			if (!badge.empty()) chip(c, badgeX, y + 3.5f, badge, Chip::Outline);
			if (pv && pv->columns.empty()) c.text(right, y + 16.5f, "unreadable", p.warn, 12, NVG_ALIGN_RIGHT);
			else c.text(right, y + 16.5f, len, p.dim, 13, NVG_ALIGN_RIGHT);
		}
		scrollbar(c, math::Rect(r.pos, Vec(r.size.x, visible() * kListRow)), b.listScroll, n, visible());
		hint("click = preview · double-click = load");
	}

	const FileEntry* fileAt(const Ctx& c, Vec pos, std::shared_ptr<const Browser::Listing>& l) const {
		Browser& b = c.module->browser;
		l = b.listing();
		const int row = int((pos.y - r.pos.y) / kListRow);
		if (!l || l->dir != b.dir || row < 0 || row >= visible()) return nullptr;
		const size_t k = size_t(row + int(b.listScroll));
		return k < l->files.size() ? &l->files[k] : nullptr;
	}

	bool press(const Ctx& c, Vec pos, int button, int) override {
		std::shared_ptr<const Browser::Listing> l;
		if (button == GLFW_MOUSE_BUTTON_LEFT)
			if (const FileEntry* f = fileAt(c, pos, l)) {
				c.module->listPick = f->path;
				c.module->preview(f->path);
			}
		return true;
	}

	void doubleClick(const Ctx& c, Vec pos) override {
		std::shared_ptr<const Browser::Listing> l;
		if (const FileEntry* f = fileAt(c, pos, l)) {
			c.module->stopPreview();
			c.module->load(f->path);
		}
	}

	bool scroll(const Ctx& c, Vec, float dy, int) override {
		Browser& b = c.module->browser;
		const auto l = b.listing();
		const int n = l ? int(l->files.size()) + (l->more ? 1 : 0) : 0;
		b.listScroll = scrolled(b.listScroll, dy, n, visible());
		return true;
	}
};

}

std::vector<std::unique_ptr<Element>> makeBrowser(math::Rect r) {
	std::vector<std::unique_ptr<Element>> out;
	const float x = r.pos.x, y = r.pos.y, w = r.size.x, top = y + 23;
	auto toolbar = std::make_unique<Toolbar>(math::Rect(Vec(x, y), Vec(w, 19)));
	const float depthRight = toolbar->save.pos.x - 84;
	out.push_back(depthSpin(math::Rect(Vec(depthRight - 108, y), Vec(108, 19))));
	out.push_back(std::move(toolbar));
	out.push_back(std::make_unique<Tree>(math::Rect(Vec(x, top), Vec(kTreeW, r.getBottom() - top))));
	out.push_back(std::make_unique<List>(math::Rect(Vec(x + kTreeW + 8, top), Vec(w - kTreeW - 8, r.getBottom() - top))));
	return out;
}

}

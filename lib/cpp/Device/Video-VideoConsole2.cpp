// ASCII CPP TAB4 CRLF
// Docutitle: (Module) Video - VideoConsole2
// Codifiers: @dosconio: 20260410
// Attribute: Arn-Covenant Any-Architect Bit-32mode Non-Dependence
// Copyright: UNISYM, under Apache License 2.0; Dosconio Mecocoa, BSD 3-Clause License
/*
	Copyright 2023 ArinaMgk

	Licensed under the Apache License, Version 2.0 (the "License");
	you may not use this file except in compliance with the License.
	You may obtain a copy of the License at

	http://www.apache.org/licenses/LICENSE-2.0
	http://unisym.org/license.html

	Unless required by applicable law or agreed to in writing, software
	distributed under the License is distributed on an "AS IS" BASIS,
	WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
	See the License for the specific language governing permissions and
	limitations under the License.
*/

// VideoConsole2 -- character-unit console with lazy on-demand rendering.
//
// ANSI/VT100 SGR color support (\x1b[...m):
//   The parser is a persistent state machine stored in the VideoConsole2
//   object itself.  Sequences like "\x1b[3" + "2m" spread across two
//   separate out() calls are handled correctly.
//
//   esc_state == 0  : idle (normal character output)
//   esc_state == 1  : ESC (0x1b) received, waiting for '[' to confirm CSI
//   esc_state == 2  : inside CSI parameter string, collecting digits / ';'
//
// Supported SGR codes:
//   0           Reset to console defaults
//   30-37       Standard foreground colors
//   38;5;n      256-color foreground
//   38;2;r;g;b  24-bit foreground
//   39          Default foreground
//   40-47       Standard background colors
//   48;5;n      256-color background
//   48;2;r;g;b  24-bit background
//   49          Default background
//   90-97       Bright foreground colors
//   100-107     Bright background colors
//   (Others consumed, attr reserved for future bold/underline/blink.)

#include "../../../inc/cpp/Device/_Video.hpp"
#include "../../../inc/cpp/Witch/TextChrome.hpp"
#include "../../../inc/cpp/reference"
#include "../../../inc/c/data.h"
#include "../../../inc/c/multichar.h"

namespace uni {

	// -------------------------------------------------------------------------
	// ANSI 16-color palette (standard 8 + bright 8, classic xterm/VGA values).
	// -------------------------------------------------------------------------
	static Color vc2AnsiColor(int idx) {
		static const uint8 tbl[16][3] = {
			{   0,   0,   0 }, // 0  Black
			{ 170,   0,   0 }, // 1  Red
			{   0, 170,   0 }, // 2  Green
			{ 170, 170,   0 }, // 3  Yellow (dark)
			{   0,   0, 170 }, // 4  Blue
			{ 170,   0, 170 }, // 5  Magenta
			{   0, 170, 170 }, // 6  Cyan
			{ 170, 170, 170 }, // 7  White (light gray)
			{  85,  85,  85 }, // 8  Bright Black (dark gray)
			{ 255,  85,  85 }, // 9  Bright Red
			{  85, 255,  85 }, // 10 Bright Green
			{ 255, 255,  85 }, // 11 Bright Yellow
			{  85,  85, 255 }, // 12 Bright Blue
			{ 255,  85, 255 }, // 13 Bright Magenta
			{  85, 255, 255 }, // 14 Bright Cyan
			{ 255, 255, 255 }, // 15 Bright White
		};
		if (idx < 0 || idx > 15) idx = 7;
		Color c; c.a = 0xFF;
		c.r = tbl[idx][0]; c.g = tbl[idx][1]; c.b = tbl[idx][2];
		return c;
	}

	// -------------------------------------------------------------------------
	// 256-color palette lookup.
	// -------------------------------------------------------------------------
	static Color vc2AnsiColor256(int n) {
		if (n < 0) n = 0; if (n > 255) n = 255;
		if (n < 16) return vc2AnsiColor(n);
		if (n >= 232) {
			uint8 v = (uint8)(8 + (n - 232) * 10);
			Color c; c.a = 0xFF; c.r = c.g = c.b = v; return c;
		}
		n -= 16;
		static const uint8 cube[6] = { 0, 95, 135, 175, 215, 255 };
		uint8 b = cube[n % 6]; n /= 6;
		uint8 g = cube[n % 6]; n /= 6;
		uint8 r = cube[n];
		Color c; c.a = 0xFF; c.r = r; c.g = g; c.b = b; return c;
	}

	// -------------------------------------------------------------------------
	// Apply one collected SGR parameter sequence.
	// params[0..nparams-1] hold the decoded values.
	// -------------------------------------------------------------------------
	static void vc2ApplySGR(VideoConsole2* con, int* params, int nparams) {
		for (int pi = 0; pi < nparams; pi++) {
			int p = params[pi];
			if (p == 0) {
				con->backcolor = con->window.color;
				con->forecolor = ~con->window.color;
				con->forecolor.a = ~con->forecolor.a;
			}
			else if (p >= 30 && p <= 37) {
				con->forecolor = vc2AnsiColor(p - 30);
			}
			else if (p == 38 && pi + 1 < nparams) {
				if (params[pi + 1] == 5 && pi + 2 < nparams) {
					con->forecolor = vc2AnsiColor256(params[pi + 2]);
					pi += 2;
				}
				else if (params[pi + 1] == 2 && pi + 4 < nparams) {
					Color col; col.a = 0xFF;
					col.r = (uint8)params[pi + 2];
					col.g = (uint8)params[pi + 3];
					col.b = (uint8)params[pi + 4];
					con->forecolor = col;
					pi += 4;
				}
			}
			else if (p == 39) {
				con->forecolor = ~con->window.color;
				con->forecolor.a = ~con->forecolor.a;
			}
			else if (p >= 40 && p <= 47) {
				con->backcolor = vc2AnsiColor(p - 40);
			}
			else if (p == 48 && pi + 1 < nparams) {
				if (params[pi + 1] == 5 && pi + 2 < nparams) {
					con->backcolor = vc2AnsiColor256(params[pi + 2]);
					pi += 2;
				}
				else if (params[pi + 1] == 2 && pi + 4 < nparams) {
					Color col; col.a = 0xFF;
					col.r = (uint8)params[pi + 2];
					col.g = (uint8)params[pi + 3];
					col.b = (uint8)params[pi + 4];
					con->backcolor = col;
					pi += 4;
				}
			}
			else if (p == 49) {
				con->backcolor = con->window.color;
			}
			else if (p >= 90 && p <= 97) {
				con->forecolor = vc2AnsiColor((p - 90) + 8);
			}
			else if (p >= 100 && p <= 107) {
				con->backcolor = vc2AnsiColor((p - 100) + 8);
			}
			// 1(bold),2(dim),3(italic),4(underline),5(blink),7(reverse) →
			// TODO: store in attr for future rendering.
		}
	}

	// -------------------------------------------------------------------------
	// Build a blank BufferChar (space) with the given colors.
	// -------------------------------------------------------------------------
	static inline BufferChar MakeBlankCell(Color fg, Color bg) {
		BufferChar c;
		c.back_color   = bg;
		c.fore_color   = fg;
		c.attr         = 0;
		c.unicode_char = (uint32)' ';
		return c;
	}

	static stduint vc2UnicodeWidth(uint32 unicode_char) {
		byte utf8[4];
		stduint length;
		if (unicode_char <= 0x7F) {
			utf8[0] = (byte)unicode_char;
			length = 1;
		}
		else if (unicode_char <= 0x7FF) {
			utf8[0] = (byte)(0xC0 | (unicode_char >> 6));
			utf8[1] = (byte)(0x80 | (unicode_char & 0x3F));
			length = 2;
		}
		else if (unicode_char >= 0xD800 && unicode_char <= 0xDFFF) {
			return 1;
		}
		else if (unicode_char <= 0xFFFF) {
			utf8[0] = (byte)(0xE0 | (unicode_char >> 12));
			utf8[1] = (byte)(0x80 | ((unicode_char >> 6) & 0x3F));
			utf8[2] = (byte)(0x80 | (unicode_char & 0x3F));
			length = 3;
		}
		else if (unicode_char <= 0x10FFFF) {
			utf8[0] = (byte)(0xF0 | (unicode_char >> 18));
			utf8[1] = (byte)(0x80 | ((unicode_char >> 12) & 0x3F));
			utf8[2] = (byte)(0x80 | ((unicode_char >> 6) & 0x3F));
			utf8[3] = (byte)(0x80 | (unicode_char & 0x3F));
			length = 4;
		}
		else return 1;

		const stduint width = ScanUTF8Width(utf8);
		return width == 2 ? 2 : 1;
	}

	// -------------------------------------------------------------------------
	// BitmapFontEngine Implementation
	// -------------------------------------------------------------------------
	stduint VideoConsole2::getLineBufferSize() const {
		if (!font_engine) return 0;
		Size2 cell_size = font_engine->GetCellSize();
		return cols * cell_size.x * cell_size.y;
	}

	// -------------------------------------------------------------------------
	// Static member
	// -------------------------------------------------------------------------
	VideoConsole2* VideoConsole2::crt_self2 = nullptr;

	// -------------------------------------------------------------------------
	// Constructor
	// -------------------------------------------------------------------------
	VideoConsole2::VideoConsole2(
		const VideoControlInterface* vci_,
		const Rectangle& win,
		const Color& fore_color,
		const Color& back_color)
		: Console_t(), SheetTrait(),
		vci(vci_),
		buffer(nullptr), size(0), font_engine(nullptr),
		forecolor(fore_color), backcolor(back_color),
		window(win)
	{
		cols = 0;
		rows = 0;
		window.color = back_color;
	}

	// -------------------------------------------------------------------------
	// setFontEngine
	// -------------------------------------------------------------------------
	void VideoConsole2::setFontEngine(const FontEngine* fe) {
		font_engine = fe;
		if (font_engine) {
			Size2 cell_size = font_engine->GetCellSize();
			size.x = window.width  / cell_size.x;
			size.y = window.height / cell_size.y;
			cols   = size.x;
			rows   = size.y;
		}
	}

	// -------------------------------------------------------------------------
	// setBuffers
	// -------------------------------------------------------------------------
	void VideoConsole2::setBuffers(Color* pixel_buf, BufferChar* text_storage, Color* line_storage) {
		buffer         = pixel_buf;
		text_buf       = text_storage;
		line_buf       = line_storage;
		if (batch_dirty_min) { delete[] batch_dirty_min; batch_dirty_min = nullptr; }
		if (batch_dirty_max) { delete[] batch_dirty_max; batch_dirty_max = nullptr; }
		if (rows) {
			batch_dirty_min = new stduint[rows];
			batch_dirty_max = new stduint[rows];
		}
		line_buf_row   = -1;
		line_buf_valid = false;
		batch_update_active = false;
		batch_full_refresh = false;
		esc_state  = 0;
		esc_nparams = 0;
		for0(k, 8) esc_params[k] = 0;
		if (text_buf) {
			BufferChar blank = MakeBlankCell(forecolor, backcolor);
			for0(i, cols * rows) text_buf[i] = blank;
		}
	}

	// -------------------------------------------------------------------------
	// Clear
	// -------------------------------------------------------------------------
	void VideoConsole2::Clear() {
		cursor.x       = 0;
		cursor.y       = 0;
		line_buf_valid = false;
		line_buf_row   = -1;
		esc_state  = 0;
		esc_nparams = 0;
		for0(k, 8) esc_params[k] = 0;
		if (text_buf) {
			BufferChar blank = MakeBlankCell(forecolor, backcolor);
			for0(i, cols * rows) text_buf[i] = blank;
		}
		if (buffer) {
			stduint total = window.width * window.height;
			Color* p = buffer;
			for0(i, total) *p++ = backcolor;
			if (sheet_parent) {
				if (batch_update_active) batch_full_refresh = true;
				else sheet_parent->Update(this, window);
			}
			else if (vci) { Rectangle r = window; r.color = backcolor; vci->DrawRectangle(r); }
		}
		else if (sheet_parent) {
			if (batch_update_active) batch_full_refresh = true;
			else sheet_parent->Update(this, window);
		}
		else if (vci) {
			Rectangle r = window; r.color = backcolor;
			vci->DrawRectangle(r);
		}
	}

	void VideoConsole2::Reconfigure(const VideoControlInterface* vci_, LayerManager& parent, const Rectangle& win) {
		if (this->timer_root_manager) {
			this->timer_root_manager->UnregisterTimer(this);
			this->timer_root_manager = nullptr;
		}

		BufferChar* old_text_buf = text_buf;
		Color* old_line_buf = line_buf;
		stduint old_cols = cols;
		stduint old_rows = rows;

		// Detach pointers so setBuffers does not delete them prematurely
		text_buf = nullptr;
		line_buf = nullptr;

		vci = vci_;
		window = win;
		window.color = backcolor;
		InitializeSheet(parent, win.getVertex(), win.getSize());

		if (font_engine) {
			Size2 cell_size = font_engine->GetCellSize();
			size.x = window.width / cell_size.x;
			size.y = window.height / cell_size.y;
			cols = size.x;
			rows = size.y;
		}
		else {
			size = Size2(0, 0);
			cols = 0;
			rows = 0;
		}

		BufferChar* text_storage = (cols && rows) ? new BufferChar[cols * rows] : nullptr;
		Color* line_storage = getLineBufferSize() ? new Color[getLineBufferSize()] : nullptr;
		setBuffers(nullptr, text_storage, line_storage);

		if (old_text_buf && text_buf) {
			stduint copy_cols = old_cols < cols ? old_cols : cols;
			stduint copy_rows = old_rows < rows ? old_rows : rows;
			for (stduint y = 0; y < copy_rows; y++) {
				for (stduint x = 0; x < copy_cols; x++) {
					text_buf[y * cols + x] = old_text_buf[y * old_cols + x];
				}
			}
		}

		if (cursor.x_signed >= (stdsint)cols) cursor.x = cols > 0 ? cols - 1 : 0;
		if (cursor.y_signed >= (stdsint)rows) cursor.y = rows > 0 ? rows - 1 : 0;

		if (old_text_buf) { delete[] old_text_buf; }
		if (old_line_buf) { delete[] old_line_buf; }

		batch_full_refresh = true;
		Start();
	}

	// -------------------------------------------------------------------------
	// Start
	// -------------------------------------------------------------------------
	void VideoConsole2::Start() {
		if (sheet_parent) sheet_parent->RegisterTimer(this);
	}

	// -------------------------------------------------------------------------
	// Stop
	// -------------------------------------------------------------------------
	void VideoConsole2::Stop() {
		if (this->timer_root_manager) {
			this->timer_root_manager->UnregisterTimer(this);
			this->timer_root_manager = nullptr;
		}
		// Use delete[] to match new[] allocation in console initialization
		if (text_buf) { delete[] text_buf; text_buf = nullptr; }
		if (line_buf) { delete[] line_buf; line_buf = nullptr; }
		if (batch_dirty_min) { delete[] batch_dirty_min; batch_dirty_min = nullptr; }
		if (batch_dirty_max) { delete[] batch_dirty_max; batch_dirty_max = nullptr; }
	}

	// -------------------------------------------------------------------------
	// doshow
	// -------------------------------------------------------------------------
	Rectangle VideoConsole2::GetCellRect(stduint cx, stduint cy) const {
		Rectangle rect;
		rect.x = cx * font_engine->GetCellSize().x;
		rect.y = cy * font_engine->GetCellSize().y;
		rect.width = font_engine->GetCellSize().x;
		rect.height = font_engine->GetCellSize().y;
		return rect;
	}

	void VideoConsole2::RefreshCell(stduint cx, stduint cy) {
		if (!font_engine || cx >= cols || cy >= rows) return;

		Rectangle cell_rect = GetCellRect(cx, cy);
		bool draw_cursor = cursor_visible && cursor.x == cx && cursor.y == cy;

		if (sheet_buffer || buffer) {
			Color* target = sheet_buffer ? sheet_buffer : buffer;
			if (draw_cursor) {
				for0(sy, cell_rect.height) {
					Color* row = target + (cell_rect.y + sy) * window.width + cell_rect.x;
					for0(sx, cell_rect.width) row[sx] = forecolor;
				}
			}
			else if (text_buf) {
				const BufferChar& cell = text_buf[cy * cols + cx];
				if (line_buf) {
					EnsureLineBuffer(cy);
					stduint row_px_w = cols * cell_rect.width;
					Color* glyph_base = line_buf + cx * cell_rect.width;
					for0(scan_y, cell_rect.height) {
						Color* dst = target + (cell_rect.y + scan_y) * window.width + cell_rect.x;
						Color* src = glyph_base + scan_y * row_px_w;
						for0(px, cell_rect.width) dst[px] = src[px];
					}
				}
				else {
					font_engine->DrawChar(target, window.width,
						cell_rect.x, cell_rect.y, cell.unicode_char,
						cell.fore_color, cell.back_color);
				}
			}
			else {
				for0(sy, cell_rect.height) {
					Color* row = target + (cell_rect.y + sy) * window.width + cell_rect.x;
					for0(sx, cell_rect.width) row[sx] = backcolor;
				}
			}
		}
		else if (vci && !sheet_parent) {
			if (draw_cursor) {
				Rectangle draw_rect = cell_rect;
				draw_rect.color = forecolor;
				vci->DrawRectangle(draw_rect);
			}
			else if (line_buf && text_buf) {
				EnsureLineBuffer(cy);
				stduint row_px_w = cols * cell_rect.width;
				Color* glyph_base = line_buf + cx * cell_rect.width;
				Color* tmp = new Color[cell_rect.width * cell_rect.height];
				if (!tmp) return;
				for0(scan_y, cell_rect.height) {
					Color* dst = tmp + scan_y * cell_rect.width;
					Color* src = glyph_base + scan_y * row_px_w;
					for0(px, cell_rect.width) dst[px] = src[px];
				}
				vci->DrawPoints(cell_rect, tmp);
				delete[] tmp;
			}
			else {
				Rectangle draw_rect = cell_rect;
				draw_rect.color = backcolor;
				vci->DrawRectangle(draw_rect);
			}
		}

		if (sheet_parent) sheet_parent->Update(this, cell_rect);
	}

	void VideoConsole2::RefreshCursorTransition(Point old_cursor, bool old_visible) {
		if (old_visible && old_cursor.x_signed >= 0 && old_cursor.y_signed >= 0) {
			RefreshCell(old_cursor.x, old_cursor.y);
		}
		if (cursor_visible && cursor.x_signed >= 0 && cursor.y_signed >= 0 &&
			(old_cursor.x != cursor.x || old_cursor.y != cursor.y || !old_visible)) {
			RefreshCell(cursor.x, cursor.y);
		}
	}

	void VideoConsole2::doshow(void*) {
		if (!font_engine || cursor.x_signed < 0 || cursor.y_signed < 0) return;
		RefreshCell(cursor.x, cursor.y);
	}

	void VideoConsole2::BeginBatchUpdate() {
		batch_update_active = true;
		batch_full_refresh = false;
		if (!batch_dirty_min || !batch_dirty_max) return;
		for0(row, rows) {
			batch_dirty_min[row] = cols;
			batch_dirty_max[row] = 0;
		}
	}

	void VideoConsole2::MarkDirtyCell(stduint cx, stduint cy, stduint span) {
		if (!batch_update_active || !batch_dirty_min || !batch_dirty_max) return;
		if (cy >= rows || cx >= cols) return;
		stduint end = cx + maxof((stduint)1, span);
		if (end > cols) end = cols;
		if (batch_dirty_min[cy] > cx) batch_dirty_min[cy] = cx;
		if (batch_dirty_max[cy] < end) batch_dirty_max[cy] = end;
	}

	void VideoConsole2::MarkDirtyRow(stduint row) {
		if (!batch_update_active) return;
		if (row >= rows) return;
		if (!batch_dirty_min || !batch_dirty_max) {
			batch_full_refresh = true;
			return;
		}
		batch_dirty_min[row] = 0;
		batch_dirty_max[row] = cols;
	}

	void VideoConsole2::FlushBatchUpdate() {
		if (!batch_update_active) return;
		batch_update_active = false;
		if (!sheet_parent || !font_engine) return;

		stduint font_w = font_engine->GetCellSize().x;
		stduint font_h = font_engine->GetCellSize().y;

		if (batch_full_refresh || !batch_dirty_min || !batch_dirty_max) {
			Rectangle full;
			full.x = 0;
			full.y = 0;
			full.width = window.width;
			full.height = rows * font_h;
			sheet_parent->Update(this, full);
			batch_full_refresh = false;
			return;
		}

		for (stduint row = 0; row < rows;) {
			stduint min_cx = batch_dirty_min[row];
			stduint max_cx = batch_dirty_max[row];
			if (min_cx >= max_cx || min_cx >= cols) {
				row++;
				continue;
			}
			if (max_cx > cols) max_cx = cols;
			stduint end_row = row + 1;
			while (end_row < rows &&
				batch_dirty_min[end_row] == min_cx &&
				batch_dirty_max[end_row] == max_cx) {
				end_row++;
			}
			Rectangle rect;
			rect.x = min_cx * font_w;
			rect.y = row * font_h;
			rect.width = (max_cx - min_cx) * font_w;
			rect.height = (end_row - row) * font_h;
			sheet_parent->Update(this, rect);
			row = end_row;
		}
		batch_full_refresh = false;
	}

	// -------------------------------------------------------------------------
	// onrupt
	// -------------------------------------------------------------------------
	void VideoConsole2::onrupt(SheetEvent event, Point rel_p, ...) {
		if (event == SheetEvent::onClick) {
			para_list args;
			para_ento(args, rel_p);
			unsigned state = para_next(args, unsigned);
			para_endo(args);
			if (state & 0b00010000) {
				cursor_visible = true;
				timer_timeout_period = 50;
				doshow(nullptr);
			}
		}
		else if (event == SheetEvent::onEnter) {
			cursor_visible = true;
			timer_timeout_period = 50;
			doshow(nullptr);
		}
		else if (event == SheetEvent::onLeave) {
			para_list args;
			para_ento(args, rel_p);
			int type = para_next(args, int);
			para_endo(args);
			if (type == 1) {
				if (sheet_parent) timer_timeout_period = 0;
				cursor_visible = false;
				doshow(nullptr);
			}
		}
		else if (event == SheetEvent::onTimer) {
			para_list args;
			para_ento(args, rel_p);
			stduint current_tick = para_next(args, stduint);
			int type             = para_next(args, int);
			para_endo(args);
			(void)current_tick; (void)type;
			cursor_visible = !cursor_visible;
			doshow(nullptr);
		}
	}

	// -------------------------------------------------------------------------
	// getPoint -- per-pixel color query for buffer-free (getPoint) mode.
	// -------------------------------------------------------------------------
	Color VideoConsole2::getPoint(Point p) {
		if (!text_buf || !font_engine) return backcolor;

		stduint font_w = font_engine->GetCellSize().x;
		stduint font_h = font_engine->GetCellSize().y;
		stduint cx = (stduint)p.x / font_w;
		stduint cy = (stduint)p.y / font_h;

		if (cx >= cols || cy >= rows) return backcolor;

		stduint gx = (stduint)p.x % font_w;
		stduint gy = (stduint)p.y % font_h;

		Color result;
		const BufferChar& cell = text_buf[cy * cols + cx];

		if (line_buf && line_buf_valid && (stdsint)cy == line_buf_row) {
			result = line_buf[gy * (cols * font_w) + cx * font_w + gx];
		}
		else if (line_buf) {
			EnsureLineBuffer(cy);
			result = line_buf[gy * (cols * font_w) + cx * font_w + gx];
		}
		else {
			result = font_engine->GetPixel(cell.unicode_char, gx, gy, cell.fore_color, cell.back_color);
		}

		if (cursor_visible && cx == cursor.x && cy == cursor.y)
			return forecolor;

		return result;
	}

	// -------------------------------------------------------------------------
	// Putchar
	// -------------------------------------------------------------------------
	void VideoConsole2::Putchar(stduint cx, stduint cy, BufferChar cell) {
		if (!text_buf || cx >= cols || cy >= rows) return;
		text_buf[cy * cols + cx] = cell;
		if ((stdsint)cy == line_buf_row) line_buf_valid = false;
	}

	// -------------------------------------------------------------------------
	// EnsureLineBuffer
	// -------------------------------------------------------------------------
	void VideoConsole2::EnsureLineBuffer(stduint row) {
		if (!line_buf || !text_buf || !font_engine) return;
		if (line_buf_valid && (stdsint)row == line_buf_row) return;

		stduint font_w   = font_engine->GetCellSize().x;
		stduint font_h   = font_engine->GetCellSize().y;
		stduint row_px_w = cols * font_w;

		for0(cx, cols) {
			const BufferChar& cell = text_buf[row * cols + cx];
			witch::control::TextChrome::RasterCellToPixels(font_engine, line_buf, row_px_w, cx * font_w,
				cell.unicode_char, cell.fore_color, cell.back_color);
		}
		line_buf_row   = (stdsint)row;
		line_buf_valid = true;
	}

	// -------------------------------------------------------------------------
	// BlitLineBuffer
	// -------------------------------------------------------------------------
	void VideoConsole2::BlitLineBuffer(stduint row) {
		if (!line_buf || !buffer || !font_engine) return;

		stduint font_w   = font_engine->GetCellSize().x;
		stduint font_h   = font_engine->GetCellSize().y;
		stduint row_px_w = cols * font_w;
		stduint py_base  = row * font_h;

		witch::control::TextChrome::BlitPixelLine(
			buffer, window.width, 0, py_base,
			line_buf, row_px_w,
			row_px_w, font_h
		);
		if (sheet_parent) {
			Rectangle strip;
			strip.x = 0; strip.y = py_base;
			strip.width = row_px_w; strip.height = font_h;
			sheet_parent->Update(this, strip);
		}
	}

	// -------------------------------------------------------------------------
	// thisRollup
	// -------------------------------------------------------------------------
	void VideoConsole2::thisRollup(stduint /*height_px*/) {
		if (!font_engine) return;
		stduint font_w = font_engine->GetCellSize().x;
		stduint font_h = font_engine->GetCellSize().y;

		if (text_buf) {
			if (rows > 1) {
				for0(r, rows - 1) {
					BufferChar* dst = text_buf + r * cols;
					BufferChar* src = text_buf + (r + 1) * cols;
					for0(c, cols) dst[c] = src[c];
				}
			}
			BufferChar blank = MakeBlankCell(forecolor, backcolor);
			BufferChar* last = text_buf + (rows - 1) * cols;
			for0(c, cols) last[c] = blank;
			InvalidateLineBuffer();

			if (buffer) {
				stduint row_px_w = cols * font_w;
				for0(r, rows) {
					EnsureLineBuffer(r);
					stduint py_base = r * font_h;
					witch::control::TextChrome::BlitPixelLine(
						buffer, window.width, 0, py_base,
						line_buf, row_px_w,
						row_px_w, font_h
					);
					line_buf_valid = false;
				}
				Rectangle full;
				full.x = 0; full.y = 0;
				full.width = window.width; full.height = (stduint)(rows * font_h);
				if (sheet_parent && !batch_update_active) sheet_parent->Update(this, full);
				else if (sheet_parent) batch_full_refresh = true;
			}
			else if (sheet_parent) {
				if (batch_update_active) batch_full_refresh = true;
				else {
					Rectangle full;
					full.x = 0; full.y = 0;
					full.width = window.width; full.height = (stduint)(rows * font_h);
					sheet_parent->Update(this, full);
				}
			}
			else if (vci) {
				if (line_buf) {
					for0(r, rows) {
						EnsureLineBuffer(r);
						Rectangle strip;
						strip.x = 0; strip.y = r * font_h;
						strip.width = cols * font_w; strip.height = font_h;
						vci->DrawPoints(strip, line_buf);
						line_buf_valid = false;
					}
				}
				else {
					vci->RollUp(font_h, window);
					Rectangle clr;
					clr.x = 0; clr.y = (rows - 1) * font_h;
					clr.width = window.width; clr.height = font_h;
					clr.color = backcolor;
					vci->DrawRectangle(clr);
				}
			}
		}
		else {
			if (buffer) {
				VideoControlInterfaceMARGB8888 bvim(buffer, window.getSize());
				Rectangle zero_rect = window; zero_rect.x = zero_rect.y = 0;
				bvim.RollUp(font_h, zero_rect);
				if (sheet_parent && !batch_update_active) sheet_parent->Update(this, zero_rect);
				else if (sheet_parent) batch_full_refresh = true;
			}
			else if (vci) {
				vci->RollUp(font_h, window);
			}
		}
	}

	void VideoConsole2::FeedLine() {
		if (!font_engine) return;
		stduint font_h = font_engine->GetCellSize().y;
		while (cursor.y >= rows) {
			cursor.y--;
			thisRollup(font_h);
		}
	}

	void VideoConsole2::curinc() {
		if (!cols || !rows) return;
		cursor.x++;
		if (cursor.x >= cols) { cursor.x = 0; cursor.y++; }
		if (cursor.y >= rows) FeedLine();
	}

	// -------------------------------------------------------------------------
	// _VideoConsole2Out -- inner output loop.
	// -------------------------------------------------------------------------
	void _VideoConsole2Out(VideoConsole2* crt_self, const char* str, stduint len) {
		if (!crt_self || !crt_self->font_engine) return;
		constexpr stduint tab_width = 8;

		stduint font_w = crt_self->font_engine->GetCellSize().x;
		stduint font_h = crt_self->font_engine->GetCellSize().y;

		// Convert UTF-8 to UTF-32 (Unicode code points) using Unisym's CscUTF
		uint32* u32_str = nullptr;
		stduint u32_bytes = CscUTF(8, 32, (pureptr_t)str, len, (pureptr_t*)&u32_str);

		stduint loop_len = len;
		const uint32* src_chars = nullptr;
		uint32* allocated_buf = nullptr;
		bool allocated_by_csc = false;

		if (u32_bytes != NONE && u32_str != nullptr) {
			loop_len = u32_bytes / sizeof(uint32);
			src_chars = u32_str;
			allocated_buf = u32_str;
			allocated_by_csc = true;
		} else {
			// Fallback: treat as raw Latin-1 bytes if conversion failed
			uint32* fallback_buf = new uint32[len];
			for0(k, len) {
				fallback_buf[k] = (uint32)(byte)str[k];
			}
			loop_len = len;
			src_chars = fallback_buf;
			allocated_buf = fallback_buf;
			allocated_by_csc = false;
		}

		for0(i, loop_len) {
			uint32 u_c = src_chars[i];
			char c = (u_c < 0x100) ? (char)u_c : '\0';

			bool consumed = false;

			if (crt_self->esc_state == 1) {
				if (c == '[') {
					crt_self->esc_state   = 2;
					crt_self->esc_nparams = 0;
					for (int k = 0; k < 8; k++) crt_self->esc_params[k] = 0;
					consumed = true;
				}
				else if (c == 'c') {
					// RIS - Reset to Initial State
					crt_self->backcolor = crt_self->window.color;
					crt_self->forecolor = ~crt_self->window.color;
					crt_self->forecolor.a = ~crt_self->forecolor.a;
					crt_self->Clear();
					crt_self->esc_state = 0;
					consumed = true;
				}
				else {
					crt_self->esc_state = 0;
				}
			}
			else if (crt_self->esc_state == 2) {
				consumed = true;
				if (c >= '0' && c <= '9') {
					if (crt_self->esc_nparams < 8)
						crt_self->esc_params[crt_self->esc_nparams] =
							crt_self->esc_params[crt_self->esc_nparams] * 10 + (c - '0');
				}
				else if (c == ';') {
					if (crt_self->esc_nparams < 7) crt_self->esc_nparams++;
				}
				else {
					crt_self->esc_nparams++;
					if (c == 'm')
						vc2ApplySGR(crt_self, crt_self->esc_params, crt_self->esc_nparams);
					crt_self->esc_state = 0;
				}
			}

			if (consumed) continue;

			if (u_c == 0) {
				if (crt_self->cursor.x > 0)
					crt_self->MarkDirtyCell((stduint)(crt_self->cursor.x - 1), (stduint)crt_self->cursor.y);
			}
			else if (c == '\x1b') {
				crt_self->esc_state = 1;
			}
			else if (c == '\n') {
				if (crt_self->buffer && crt_self->line_buf) {
					stduint cur_row = (stduint)crt_self->cursor.y;
					crt_self->EnsureLineBuffer(cur_row);
					crt_self->BlitLineBuffer(cur_row);
				}
				crt_self->cursor.x = 0;
				crt_self->cursor.y++;
				crt_self->FeedLine();

				if (crt_self->update_method == 2 && crt_self->cursor.y > 0)
					crt_self->MarkDirtyRow((stduint)(crt_self->cursor.y - 1));
			}
			else if (c == '\r') {
				crt_self->cursor.x = 0;
			}
			else if (c == '\t') {
				const stduint offset = (stduint)crt_self->cursor.x % tab_width;
				const stduint spaces = tab_width - offset;
				for0(space, spaces) crt_self->curinc();
			}
			else if (c == '\a') {
				crt_self->Bell();
			}
			else if (c == '\b') {
				if (crt_self->cursor.x > 0)
					crt_self->cursor.x--;
				else if (crt_self->cursor.y > 0) {
					crt_self->cursor.y--;
					crt_self->cursor.x = (stdsint)crt_self->cols - 1;
				}
			}
			else if ((byte)c == (byte)'\xFF' && _LIMIT - i > 1) {
				byte color = str[++i];
				if (color == (byte)0xFF) {
					crt_self->backcolor = crt_self->window.color;
					crt_self->forecolor = ~crt_self->window.color;
					crt_self->forecolor.a = ~crt_self->forecolor.a;
					continue;
				}
				Color col; col.a = 0xFF;
				col.b = (color & 0b00010000) ? 0xFA : 0;
				col.g = (color & 0b00100000) ? 0xFA : 0;
				col.r = (color & 0b01000000) ? 0xFA : 0;
				crt_self->forecolor = col;
				col.b = (color & 0b00000001) ? 0xFA : 0;
				col.g = (color & 0b00000010) ? 0xFA : 0;
				col.r = (color & 0b00000100) ? 0xFA : 0;
				crt_self->backcolor = col;
			}
			else if ((byte)c == (byte)'\xFE' && _LIMIT - i > 3) {
				Color col; col.a = 0xFF;
				col.b = str[++i]; col.g = str[++i]; col.r = str[++i];
				crt_self->backcolor = col;
			}
			else {
				stduint cx = (stduint)crt_self->cursor.x;
				stduint cy = (stduint)crt_self->cursor.y;

				BufferChar cell;
				cell.back_color   = crt_self->backcolor;
				cell.fore_color   = crt_self->forecolor;
				cell.attr         = 0;
				cell.unicode_char = (uint32)u_c;
				crt_self->Putchar(cx, cy, cell);

				if (crt_self->line_buf && (stdsint)cy == crt_self->line_buf_row) {
					stduint row_px_w = crt_self->cols * font_w;
					crt_self->font_engine->DrawChar(crt_self->line_buf, row_px_w,
						cx * font_w, 0, cell.unicode_char,
						cell.fore_color, cell.back_color);
					crt_self->line_buf_valid = true;
				}

				if (crt_self->buffer) {
					if (crt_self->line_buf) {
						crt_self->EnsureLineBuffer(cy);
						stduint row_px_w = crt_self->cols * font_w;
						stduint py_base  = cy * font_h;
						Color* glyph_base = crt_self->line_buf + cx * font_w;
						for0(scan_y, font_h) {
							Color* dst = crt_self->buffer
								+ (py_base + scan_y) * crt_self->window.width
								+ cx * font_w;
							Color* src = glyph_base + scan_y * row_px_w;
							for0(px, font_w) dst[px] = src[px];
						}
					}
					else {
						crt_self->font_engine->DrawChar(crt_self->buffer, crt_self->window.width,
							cx * font_w, cy * font_h, cell.unicode_char,
							cell.fore_color, cell.back_color);
					}
				}

				if (vc2UnicodeWidth(u_c) == 2) {
					// [Double-wide CJK character]
					if (crt_self->update_method >= 1)
						crt_self->MarkDirtyCell(cx, cy, 2);

					// Move to next cell to place the dummy placeholder
					crt_self->curinc();
					stduint dummy_cx = (stduint)crt_self->cursor.x;
					stduint dummy_cy = (stduint)crt_self->cursor.y;

					BufferChar dummy_cell;
					dummy_cell.back_color   = crt_self->backcolor;
					dummy_cell.fore_color   = crt_self->forecolor;
					dummy_cell.attr         = 0;
					dummy_cell.unicode_char = 0xFFFFFFFF; // Double-wide dummy placeholder
					crt_self->Putchar(dummy_cx, dummy_cy, dummy_cell);

					if (crt_self->line_buf && (stdsint)dummy_cy == crt_self->line_buf_row) {
						stduint row_px_w = crt_self->cols * font_w;
						crt_self->font_engine->DrawChar(crt_self->line_buf, row_px_w,
							dummy_cx * font_w, 0, dummy_cell.unicode_char,
							dummy_cell.fore_color, dummy_cell.back_color);
						crt_self->line_buf_valid = true;
					}

					if (crt_self->buffer) {
						if (crt_self->line_buf) {
							crt_self->EnsureLineBuffer(dummy_cy);
							stduint row_px_w = crt_self->cols * font_w;
							stduint py_base  = dummy_cy * font_h;
							Color* glyph_base = crt_self->line_buf + dummy_cx * font_w;
							for0(scan_y, font_h) {
								Color* dst = crt_self->buffer
									+ (py_base + scan_y) * crt_self->window.width
									+ dummy_cx * font_w;
								Color* src = glyph_base + scan_y * row_px_w;
								for0(px, font_w) dst[px] = src[px];
							}
						}
						else {
							crt_self->font_engine->DrawChar(crt_self->buffer, crt_self->window.width,
								dummy_cx * font_w, dummy_cy * font_h, dummy_cell.unicode_char,
								dummy_cell.fore_color, dummy_cell.back_color);
						}
					}
					// Finally, advance cursor past the dummy cell
					crt_self->curinc();
				} else {
					// [Regular single-wide character]
					if (crt_self->update_method >= 1)
						crt_self->MarkDirtyCell(cx, cy);
					crt_self->curinc();
				}
			}
		}
		if (allocated_buf) {
			if (allocated_by_csc) {
				memfree(allocated_buf);
			} else {
				delete[] allocated_buf;
			}
		}
	}

	// -------------------------------------------------------------------------
	// out / inn
	// -------------------------------------------------------------------------
	int VideoConsole2::out(const char* str, stduint len) {
		if (!font_engine) {
			plogerro("VideoConsole2: Attempted to print characters without a bound FontEngine!");
			return -1;
		}
		Point old_cursor = cursor;
		bool old_visible = cursor_visible;
		cursor_visible = false;
		BeginBatchUpdate();

		_VideoConsole2Out(this, str, len);
		FlushBatchUpdate();

		cursor_visible = old_visible;
		RefreshCursorTransition(old_cursor, old_visible);
		return 0;
	}
	int VideoConsole2::inn() {
		return _TEMP 0;
	}

} // namespace uni

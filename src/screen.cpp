#include <algorithm>

#include "colors.h"
#include "config.h"
#include "power_manager.h"
#include "screen.h"

Screen& Screen::getInstance(){
    PowerManager& pm = PowerManager::getInstance();
    Configuration& config = Configuration::getInstance();
    const Layout layout = config.get_layout();
    static Screen instance(pm.get_tft(), layout_rows(layout), layout_text_lines(layout));
    return instance;
}

const unsigned char airplane_bitmap[] PROGMEM = {
    0x00, 0x18, 0x00, // ...........##...........
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0xff, 0x00, // ........########........
    0x01, 0xff, 0x80, // .......##########.......
    0x03, 0xff, 0xc0, // ......############......
    0x07, 0xff, 0xe0, // .....##############.....
    0x0f, 0xff, 0xf0, // ....################....
    0x1f, 0xff, 0xf8, // ...##################...
    0x3f, 0x3c, 0xfc, // ..######..####..######..
    0x7c, 0x3c, 0x3e, // .#####....####....#####.
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0x3c, 0x00, // ..........####..........
    0x00, 0x7e, 0x00, // ..........####..........
    0x00, 0xFF, 0x00, // ........########........
    0x01, 0xe7, 0x80, // .......####...###.......
    0x03, 0x83, 0xc0, // ......###......###......
    0x07, 0x00, 0xe0, // .....###........###.....
};

const uint8_t wheelchair_bitmap[] PROGMEM = {
    0x00, 0xe0, 0x00, // ........###.............
    0x01, 0xf0, 0x00, // .......#####............
    0x01, 0xf0, 0x00, // .......#####............
    0x01, 0xf0, 0x00, // .......#####............
    0x00, 0xe0, 0x00, // ........###.............
    0x00, 0x40, 0x00, // .........#..............
    0x00, 0x00, 0x00, // .........##########.....
    0x00, 0x7f, 0xe0, // .........#..............
    0x00, 0x40, 0x00, // .........#..............
    0x01, 0xf0, 0x00, // .......#####............
    0x02, 0x48, 0x00, // ......#..#..#...........
    0x04, 0x37, 0x00, // .....#...######.........
    0x08, 0x03, 0x00, // ....#.........##........
    0x10, 0xe1, 0x00, // ...#....###....#........
    0x11, 0xf1, 0x80, // ...#...#####...##.......
    0x11, 0xf1, 0x80, // ...#...#####...##.......
    0x11, 0xf1, 0x40, // ...#...#####...#.#......
    0x10, 0xe1, 0x20, // ...#....###....#..#.....
    0x08, 0x02, 0x10, // ....#.........#....#....
    0x04, 0x04, 0x08, // .....#.......#......#...
    0x02, 0x08, 0x00, // ......#.....#...........
    0x01, 0xf0, 0x00, // .......#####............
    0x00, 0x00, 0x00, // ........................
};

const uint8_t wheelchair_line_bitmap[] PROGMEM = {
    0x00, 0xe0, 0x00, // ........###.............
    0x01, 0xf0, 0x00, // .......#####............
    0x01, 0xf0, 0x00, // .......#####............
    0x01, 0xf0, 0x00, // .......#####............
    0x00, 0xe0, 0x00, // ........###.............
    0x00, 0x40, 0x00, // .........#..............
    0x00, 0x00, 0x00, // .........##########.....
    0x00, 0x7f, 0xe0, // .........#..............
    0x00, 0x40, 0x00, // .........#..............
    0x01, 0xf0, 0x00, // .......#####............
    0x02, 0x48, 0x00, // ......#..#..#...........
    0x04, 0x37, 0x00, // .....#...######.........
    0x08, 0x03, 0x00, // ....#.........##........
    0x10, 0xe1, 0x00, // ...#....###....#........
    0x11, 0xf1, 0x80, // ...#...#####...##.......
    0x11, 0xf1, 0x80, // ...#...#####...##.......
    0x11, 0xf1, 0x40, // ...#...#####...#.#......
    0x10, 0xe1, 0x20, // ...#....###....#..#.....
    0x08, 0x02, 0x10, // ....#.........#....#....
    0x04, 0x04, 0x08, // .....#.......#......#...
    0x02, 0x08, 0x00, // ......#.....#...........
    0x01, 0xf0, 0x00, // .......#####............
    0x1f, 0xff, 0xf8, // ...##################...
};

Screen::Screen(TFT_eSPI& tft, int cnt_rows, int cnt_text_lines)
: _tft(tft),
  px_max_width_name_text(0),
  px_max_width_countdown_text(0),
  px_separate_line_height(3),
  px_margin_lines(2),
  cnt_rows(0),
  number_text_lines(0),
  px_margin(8),
  px_min_text_sprite(std::numeric_limits<int>::max()) {
    SetLayout(cnt_rows, cnt_text_lines);
    this->internal_mutex = xSemaphoreCreateMutex();
}

BaseType_t Screen::acquire() {
    return xSemaphoreTake(this->internal_mutex, portMAX_DELAY);
}

void Screen::release() {
    if (this->internal_mutex != NULL) {
        xSemaphoreGive(this->internal_mutex);
    }
}

void Screen::SetLayout(int num_rows, int num_text_lines){
    if (cnt_rows != num_rows || number_text_lines != num_text_lines){
        clear();
        cnt_rows = num_rows;
        number_text_lines = num_text_lines;
        // Columns are measured again, SetMaxCountdownTextWidth_px only grows
        px_max_width_name_text = 0;
        px_max_width_countdown_text = 0;
        // Rows move to new positions, so every row starts over
        vec_scrolls_coords.assign(cnt_rows, std::vector<int>(number_text_lines, 0));
        vec_init_scrolls_coords.assign(cnt_rows, std::vector<bool>(number_text_lines, false));
        scroll_states.assign(cnt_rows, std::vector<ScrollState>(number_text_lines, ScrollState::WAIT_BEFORE));
        scroll_timestamps.assign(cnt_rows, std::vector<uint32_t>(number_text_lines, 0));
        last_middle_text.assign(cnt_rows, String());
    }
}

void Screen::SetRows(const std::vector<ScreenEntity>& vec_screen_entity) {
    // Calculate the sizes before rendering and take the max of each row
    const GFXfont* p_font = &FreeSansBold12pt8b;
    std::vector<int> sizes_name;
    std::vector<int> sizes_countdown;
    for (size_t i = 0; i < vec_screen_entity.size(); ++i) {
        if (i > cnt_rows - 1) {
            return;
        }
        const ScreenEntity& monitor = vec_screen_entity[i];
        
        // Calculate max Sides text block size.
        sizes_name.push_back(CalculateFontWidth_px(p_font, monitor.right_txt));
        sizes_countdown.push_back(CalculateFontWidth_px(p_font, monitor.left_txt));
    }
    if (sizes_name.size() > 0) {
        SetMaxNameTextWidth_px(*std::max_element(sizes_name.begin(), sizes_name.end()));
    }
    if (sizes_countdown.size() > 0) {
        SetMaxCountdownTextWidth_px(*std::max_element(sizes_countdown.begin(), sizes_countdown.end()));
    }
        
    for (size_t i = 0; i < vec_screen_entity.size(); ++i) {
        DrawRow(vec_screen_entity[i], i);
    }
}

void Screen::DrawRow(const ScreenEntity& monitor, int idx_row) {
    if (idx_row > cnt_rows - 1) {
        return;
    }
    // All texts use the same font, the countdown is on the row's last text line
    const GFXfont* p_font = &FreeSansBold12pt8b;
    DrawName(monitor.right_txt, idx_row, p_font);
    DrawCountdown(monitor.left_txt, idx_row, p_font);
    DrawMiddleText(monitor.lines, monitor.is_barrier_free, monitor.has_folding_ramp, monitor.is_airport, idx_row);

    // Draw Separet Lines
    drawLines();
}

void Screen::AppendUtf8(String& output, uint32_t codepoint) {
    if (codepoint < 0x80) {
        output += (char)codepoint;
    } else if (codepoint < 0x800) {
        output += (char)(0xC0 | (codepoint >> 6));
        output += (char)(0x80 | (codepoint & 0x3F));
    } else if (codepoint < 0x10000) {
        output += (char)(0xE0 | (codepoint >> 12));
        output += (char)(0x80 | ((codepoint >> 6) & 0x3F));
        output += (char)(0x80 | (codepoint & 0x3F));
    } else {
        output += (char)(0xF0 | (codepoint >> 18));
        output += (char)(0x80 | ((codepoint >> 12) & 0x3F));
        output += (char)(0x80 | ((codepoint >> 6) & 0x3F));
        output += (char)(0x80 | (codepoint & 0x3F));
    }
}

String Screen::NormaliseText(const String& input) {
    String output;
    output.reserve(input.length());
    const int len = input.length();
    for (int i = 0; i < len; ++i) {
        const uint8_t c = (uint8_t)input[i];
        if (c < 0x80) {
            output += (char)c;
            continue;
        }
        // Decode the UTF-8 sequence, invalid bytes are skipped
        int extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (extra < 0 || i + extra >= len) continue;
        uint32_t cp = c & (0x3F >> extra);
        bool valid = true;
        for (int k = 1; k <= extra; ++k) {
            const uint8_t next = (uint8_t)input[i + k];
            if ((next & 0xC0) != 0x80) { valid = false; break; }
            cp = (cp << 6) | (next & 0x3F);
        }
        if (!valid) continue;
        i += extra;

        if (cp == 0xA0) {
            output += ' ';  // non-breaking space
        } else if (cp > 0xA0 && cp <= 0xFF) {
            AppendUtf8(output, cp);  // in the Latin-1 fonts
        } else if (cp >= 0x2010 && cp <= 0x2015) {
            output += '-';  // hyphens and dashes
        } else if (cp >= 0x2018 && cp <= 0x201B) {
            output += '\'';
        } else if (cp >= 0x201C && cp <= 0x201F) {
            output += '"';
        } else if (cp == 0x2026) {
            output += "...";
        } else if (cp == 0x1E9E) {
            AppendUtf8(output, 0xDF);  // capital ẞ is not in Latin-1
        } else if (cp == 0x20AC) {
            output += "EUR";
        }
        // Anything else (zero width space, emoji, ...) cannot be drawn and is dropped
    }
    return output;
}

int Screen::GetNumberRows(){
    return cnt_rows;
}

void Screen::DrawCenteredText(const String& text){
    const GFXfont* p_font = &FreeSansBold12pt8b;

    // Calculate dimensions
    auto& vec_scroll_cord = vec_scrolls_coords[0];
    auto& is_init_cords = vec_init_scrolls_coords[0];
    int px_height_font = CalculatefontHeight_px(p_font);
    int px_width = _tft.width() - px_margin * 2;

    SetMinTextSprite_px(px_width);

    // Create and configure sprite
    TFT_eSprite sprite(&_tft);
    sprite.createSprite(px_width, px_height_font);
    int px_full_string = CalculateFontWidth_px(p_font, text.c_str());

    // Reset to the right edge of the screen
    if (vec_scroll_cord[0] < (px_full_string * -1)) {
        vec_scroll_cord[0] = sprite.width();
    }
    if (px_full_string > px_width) {
        //scroll text 2 is mean px per frame
        vec_scroll_cord[0] -= SCROLLRATE;
        if (!is_init_cords[0] && text.length()) {
            // Scroll if text is bigger than available space
            vec_scroll_cord[0] = sprite.width();
            is_init_cords[0] = true;
        }
    } else if (px_full_string < vec_scroll_cord[0]) {
        // reset sscrolls cord
        vec_scroll_cord[0] = 0;
        is_init_cords[0] = false;
    }

    // Draw text on the sprite
    sprite.setTextColor(COLOR_TEXT_YELLOW);
    sprite.fillSprite(COLOR_BG);
    sprite.setFreeFont(p_font);
    sprite.drawString(text.c_str(), vec_scroll_cord[0], 0);

    // Push sprite to display
    int x_cord = px_margin;
    int y_cord = (_tft.height() - px_height_font) / 2;
    sprite.pushSprite(x_cord, y_cord);
    sprite.deleteSprite();

}

void Screen::clear() {
    _tft.fillScreen(COLOR_BG);
}

void Screen::DrawCountdown(const String& countdown, int idx_row, const GFXfont* pFont) const {
    int px_font_width = CalculateFontWidth_px(pFont, countdown);

    int px_dx_countdown_margin = _tft.width() - px_font_width - px_margin;

    DrawTextOnSprite(countdown, px_dx_countdown_margin, CountdownY_px(idx_row, pFont), pFont, GetMaxCountdownTextWidth_px());
}

void Screen::DrawName(const String& name, int row, const GFXfont* pFont) const {
    // On the same line as the destination (first text line), not centered in the row
    const int px_width = GetMaxNameTextWidth_px();
    const int px_height_font = CalculatefontHeight_px(pFont);
    if (px_width <= 0 || px_height_font <= 0) {
        return;
    }
    // The sprite spans the whole column, so a shorter name leaves nothing of the previous one
    TFT_eSprite sprite(&_tft);
    sprite.createSprite(px_width, px_height_font);
    sprite.fillSprite(COLOR_BG);
    sprite.setTextColor(COLOR_TEXT_YELLOW);
    sprite.setFreeFont(pFont);
    sprite.drawString(name, 0, 0);
    sprite.pushSprite(px_margin, TextLineY_px(row, 0));
    sprite.deleteSprite();
}

void Screen::DrawMiddleText(const std::vector<String>& vec_text_lines, bool is_barrier_free, bool has_folding_ramp, bool is_airport, int idx_row) {

    const GFXfont* p_font = &FreeSansBold12pt8b;
    // Calculate dimensions
    auto& vec_scroll_cord = vec_scrolls_coords[idx_row];
    auto& is_init_cords = vec_init_scrolls_coords[idx_row];
    auto& vec_scroll_state = scroll_states[idx_row];
    auto& vec_scroll_ts = scroll_timestamps[idx_row];

    // Restart scrolling when the row shows another text (new page or new data)
    String text_key;
    for (const String& text_line : vec_text_lines) {
        text_key += text_line;
        text_key += '\n';
    }
    if (text_key != last_middle_text[idx_row]) {
        last_middle_text[idx_row] = text_key;
        std::fill(vec_scroll_cord.begin(), vec_scroll_cord.end(), 0);
        std::fill(is_init_cords.begin(), is_init_cords.end(), false);
        std::fill(vec_scroll_state.begin(), vec_scroll_state.end(), ScrollState::WAIT_BEFORE);
        std::fill(vec_scroll_ts.begin(), vec_scroll_ts.end(), 0);
    }

    int px_width_countdown = GetMaxCountdownTextWidth_px();
    int px_width_stopcode = GetMaxNameTextWidth_px();
    int px_height_font = CalculatefontHeight_px(p_font);
    // Minus two margins for name and two margins for countdown
    // 4 is count margin around Coundown and Stop code
    int px_width = _tft.width() - px_width_countdown - px_width_stopcode - px_margin * 4;
    if (px_width <= 0 || px_height_font <= 0) {
        Serial.println(F("Sprite dimensions invalid!"));
        return;
    }

    SetMinTextSprite_px(px_width);


    // Create and configure sprite
    TFT_eSprite sprite(&_tft);
    sprite.createSprite(px_width, px_height_font);

    constexpr int px_wheelchair = 23;
    constexpr int px_airplane = 24;
    int cnt_lines_actual = static_cast<int>(vec_text_lines.size());
    for (int i = 0; i < std::min(number_text_lines, cnt_lines_actual); ++i) {
        bool draw_wheelchair = i == 0 && is_barrier_free;
        bool draw_airplane = i == 0 && is_airport;
        uint32_t now = millis();
        int px_full_text = CalculateFontWidth_px(p_font, vec_text_lines[i].c_str());
        int px_full_string = px_full_text;
        if (draw_wheelchair){
            px_full_string += px_wheelchair;
        } else if (draw_airplane){
            px_full_string += px_airplane + 3;
        }

        // Reset to the right edge of the screen
        int px_to_scroll = px_full_string - px_width;
        bool do_scrolling = px_to_scroll > 0;

        switch (vec_scroll_state[i]) {
            case WAIT_BEFORE:
                if (do_scrolling) {
                    if (vec_scroll_ts[i] == 0) {
                        vec_scroll_ts[i] = now;
                        vec_scroll_cord[i] = 0;//sprite.width()
                    }
                    if (now - vec_scroll_ts[i] >= DELAY_SCROLL) {
                        vec_scroll_state[i] = SCROLLING;
                    }
                } else {
                    vec_scroll_cord[i] = 0;
                }
                break;

            case SCROLLING:
                if (do_scrolling) {
                    //scroll text 2 is mean px per frame
                    vec_scroll_cord[i] -= SCROLLRATE;
                    if (i > 0 && !is_init_cords[i] && vec_text_lines[i].length()) {
                        // Scroll if text is bigger than available space
                        vec_scroll_cord[i] = 0;//sprite.width();
                        is_init_cords[i] = true;
                    }
                } else if (px_full_text < vec_scroll_cord[i]) {
                    // reset scrolls cord
                    vec_scroll_cord[i] = 0;
                    is_init_cords[i] = false;
                }
                // Scrolling Finished
                if (vec_scroll_cord[i] <= (px_to_scroll * -1)) {
                    vec_scroll_ts[i] = now;
                    vec_scroll_state[i] = WAIT_AFTER;
                }
                break;

            case WAIT_AFTER:
                if (do_scrolling) {
                    if (now - vec_scroll_ts[i] >= DELAY_SCROLL) {
                        // reset scroll coordinates
                        vec_scroll_cord[i] = 0; //sprite.width()
                        vec_scroll_state[i] = WAIT_BEFORE;
                        vec_scroll_ts[i] = now;
                    }
                } else {
                    vec_scroll_cord[i] = 0;
                }
                break;
        }

        // Draw text on the sprite
        sprite.setTextColor(COLOR_TEXT_YELLOW);
        sprite.fillSprite(COLOR_BG);
        sprite.setFreeFont(p_font);
        sprite.drawString(vec_text_lines[i].c_str(), vec_scroll_cord[i], 0);

        if (draw_wheelchair) {
            sprite.drawBitmap(
                px_full_string - px_wheelchair + vec_scroll_cord[i],
                0,
                !has_folding_ramp ? wheelchair_line_bitmap : wheelchair_bitmap,
                px_wheelchair, 22,
                COLOR_TEXT_YELLOW, COLOR_BG
            );
        } else if (draw_airplane) {
            sprite.drawBitmap(
                px_full_string - px_airplane + vec_scroll_cord[i],
                0,
                airplane_bitmap,
                px_airplane, 20,
                COLOR_TEXT_YELLOW, COLOR_BG
            );
        }

        // Push sprite to display
        int x_cord = px_margin + px_margin + px_width_stopcode;
        int y_cord = TextLineY_px(idx_row, i);
        sprite.pushSprite(x_cord, y_cord);
    }
    sprite.deleteSprite();
}

void Screen::DrawTextOnSprite(const String& text, int x, int y, const GFXfont* p_font, int px_max_width) const {
    const int px_width_sprite = CalculateFontWidth_px(p_font, text);
    const int px_height_font = CalculatefontHeight_px(p_font);

    TFT_eSprite sprite(&_tft);
    TFT_eSprite bg_left_sprite(&_tft);
    TFT_eSprite bg_right_sprite(&_tft);
    // TFT_eSprite bg_sprite(&_tft);  // Separate sprite for squares

    // Set background colors based on DEBUG mode
    uint16_t color_left, color_middle, color_right;
    //#define DEBUG_DrawTextOnSprite
    #ifdef DEBUG_DrawTextOnSprite
    leftColor = TFT_GREEN;
    middleColor = TFT_RED;
    rightColor = TFT_BLUE;
    #else
    color_left = color_middle = color_right = COLOR_BG;
    #endif

    // Special symbols that draw manualy
    bool drawTopRightSquare = text == String("◱");
    bool drawBottomLeftSquare = text == String("◳");

    if (drawTopRightSquare || drawBottomLeftSquare) {
        sprite.createSprite(px_height_font, px_height_font);
        sprite.fillSprite(color_middle);
        int px_sqaure_size = (px_height_font / 2) - 6;
        if (drawTopRightSquare) {
        // down left
        sprite.fillRect(px_height_font / 2, 0, px_sqaure_size, px_sqaure_size,
                        TFT_YELLOW);
        // up right
        sprite.fillRect(0, px_height_font / 2, px_sqaure_size, px_sqaure_size,
                        TFT_YELLOW);
        } else if (drawBottomLeftSquare) {
        // left up
        sprite.fillRect(0, 0, px_sqaure_size, px_sqaure_size, TFT_YELLOW);
        // down right
        sprite.fillRect(px_height_font / 2, px_height_font / 2, px_sqaure_size,
                        px_sqaure_size, TFT_YELLOW);
        }

    } else {
        sprite.createSprite(px_width_sprite, px_height_font);
        sprite.fillSprite(color_middle);
        sprite.setTextColor(COLOR_TEXT_YELLOW);
        sprite.setFreeFont(p_font);
        sprite.drawString(text, 0, 0);
    }
    // if (px_width_sprite < px_max_width) {
    //  Create and display left background sprite
    bg_left_sprite.createSprite(px_max_width - px_width_sprite, px_height_font);
    bg_left_sprite.fillSprite(color_left);
    int bg_left_x_cord = x - (px_max_width - px_width_sprite);
    int bg_left_y_cord = y;
    bg_left_sprite.pushSprite(bg_left_x_cord, bg_left_y_cord);
    bg_left_sprite.deleteSprite();

    // Create and display right background sprite
    const int bg_right_x = x + px_width_sprite;
    const int bg_right_width = px_max_width - px_width_sprite;
    bg_right_sprite.createSprite(bg_right_width, px_height_font);
    bg_right_sprite.fillSprite(color_right);
    bg_right_sprite.pushSprite(bg_right_x, y);
    bg_right_sprite.deleteSprite();
    //}

    // Create and display text sprite
    /*sprite.createSprite(px_width_sprite, px_height_font);
            sprite.fillSprite(color_middle);
            sprite.setTextColor(COLOR_TEXT_YELLOW);
            sprite.setFreeFont(p_font);
            sprite.drawString(text, 0, 0);*/
    sprite.pushSprite(x, y);
    sprite.deleteSprite();
}

void Screen::drawLines() const {
    // Create a TFT_eSprite for drawing separator lines
    TFT_eSprite lines_separator(&_tft);
    // Create a N-pixel tall sprite
    lines_separator.createSprite(_tft.width(), px_separate_line_height);

    for (int i = 1; i < cnt_rows; ++i) {
        int y_cord = SeparatorY_px(i);
        // Clear the sprite and draw a horizontal line
        lines_separator.fillSprite(TFT_BLACK);
        lines_separator.drawFastHLine(0, 0, _tft.width(), TFT_BLACK);

        // Push the sprite to display at the specified Y-coordinate
        lines_separator.pushSprite(0, y_cord);
    }
    // Delete the sprite to free up memory
    lines_separator.deleteSprite();
}

void Screen::SetMaxNameTextWidth_px(int px_w) {
    if (px_w != px_max_width_name_text) {
        px_max_width_name_text = px_w;
        this->clear();
    }
}

void Screen::SetMaxCountdownTextWidth_px(int px_w) {
    if (px_w > px_max_width_countdown_text) {
        px_max_width_countdown_text = px_w;
        this->clear();
    }
}

int Screen::GetMaxCountdownTextWidth_px() const {
    return px_max_width_countdown_text;
}

int Screen::GetMaxNameTextWidth_px() const {
    return px_max_width_name_text;
}

// Vertical layout: the rows divide the screen height evenly. In each row the text block, from the top of
// the first line's capitals to the baseline of its last line, is centered. Descenders are left out of the
// centering because most text has none, so the space above the first and below the last row looks equal.
int Screen::TextBlockHeight_px() const {
    const GFXfont* p_font = &FreeSansBold12pt8b;
    const int px_line_pitch = CalculatefontHeight_px(p_font) + px_margin_lines;
    return (number_text_lines - 1) * px_line_pitch + CalculateFontAscent_px(p_font);
}

int Screen::TextLineY_px(int idx_row, int idx_line) const {
    const GFXfont* p_font = &FreeSansBold12pt8b;
    const double px_row_pitch = static_cast<double>(_tft.height()) / cnt_rows;
    const double px_first_line = idx_row * px_row_pitch + (px_row_pitch - TextBlockHeight_px()) / 2.0;
    const int px_line_pitch = CalculatefontHeight_px(p_font) + px_margin_lines;
    // Sprites are drawn with the top of the tallest glyph at the sprite top
    return static_cast<int>(lround(px_first_line)) + idx_line * px_line_pitch;
}

int Screen::CountdownY_px(int idx_row, const GFXfont* p_font) const {
    // On the baseline of the row's last text line (the stop or platform line in the detailed layout)
    const int px_last_line = TextLineY_px(idx_row, number_text_lines - 1);
    return px_last_line + CalculateFontAscent_px(&FreeSansBold12pt8b) - CalculateFontAscent_px(p_font);
}

int Screen::SeparatorY_px(int idx_row) const {
    // Between the bottom of the previous row's sprites (incl. descenders) and the top of this row's,
    // drawing over a sprite would make both redraw the same pixels every frame and flicker
    const int px_prev_end = std::max(
        TextLineY_px(idx_row - 1, number_text_lines - 1) + CalculatefontHeight_px(&FreeSansBold12pt8b),
        CountdownY_px(idx_row - 1, &FreeSansBold12pt8b) + CalculatefontHeight_px(&FreeSansBold12pt8b)
    );
    const int px_next_start = std::min(TextLineY_px(idx_row, 0), CountdownY_px(idx_row, &FreeSansBold12pt8b));
    return px_prev_end + (px_next_start - px_prev_end - px_separate_line_height) / 2;
}

int Screen::CalculateFontAscent_px(const GFXfont* p_font) const {
    // Same as TFT_eSPI's glyph_ab: drawString puts the baseline this far below the given y
    auto it = font_ascent_cache.find(p_font);
    if (it != font_ascent_cache.end()) {
        return it->second;
    }
    const GFXglyph* glyphs = reinterpret_cast<const GFXglyph*>(p_font->glyph);
    const uint16_t cnt_glyphs = p_font->last - p_font->first;
    int px_ascent = 0;
    for (uint16_t i = 0; i < cnt_glyphs; ++i) {
        px_ascent = std::max(px_ascent, -static_cast<int>(glyphs[i].yOffset));
    }
    font_ascent_cache[p_font] = px_ascent;
    return px_ascent;
}

int Screen::CalculateFontWidth_px(const GFXfont* p_font, const String& str) const {
    // This symbol not exist in p_font this squares draw manuany
    // In squeres Width == Height
    if (str == String("◱") || str == String("◳")) {
        return CalculatefontHeight_px(p_font);  // height == px_width in square
    }

    TFT_eSprite Calculator = TFT_eSprite(&_tft);
    Calculator.setFreeFont(p_font);
    int px_w = Calculator.textWidth(str);
    Calculator.deleteSprite();
    return px_w;
}

int Screen::CalculatefontHeight_px(const GFXfont* p_font) const {
    // Getter V1
    // TFT_eSprite Calculator = TFT_eSprite(&_tft);
    // Calculator.createSprite(_tft.px_width() * 8, _tft.height());
    // Calculator.setFreeFont(p_font);
    // return Calculator.px_height_font();

    // Getter V2
    // Check if the height has already been calculated for this p_font
    auto it = font_height_cache.find(p_font);
    if (it != font_height_cache.end()) {
        //   If yes, return the stored value
        return it->second;
    }

    const char* t =
        "abcdefghijklmnopqrstuvwxyz"
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
        "0123456789";
    TFT_eSprite Calculator = TFT_eSprite(&_tft);
    Calculator.setFreeFont(p_font);

    uint16_t len = strlen(t);
    uint16_t maxH = 0;

    for (uint16_t i = 0; i < len; i++) {
        uint16_t unicode = t[i];
        uint16_t gNum = unicode - p_font->first;
        if (gNum >= p_font->last) continue;  // Skip undefined characters

        GFXglyph* glyph = &(((GFXglyph*)p_font->glyph))[gNum];
        uint16_t h = glyph->height;

        if (h > maxH) maxH = h;
    }

    int height = maxH ? maxH + 1 : 0;

    // Save the calculated value in the cache
    font_height_cache[p_font] = height;

    return height;
}

void Screen::SetMinTextSprite_px(int px_min) {
    px_min_text_sprite = min(px_min_text_sprite, px_min);
}

void Screen::FullResetScroll() {
    for (size_t i = 0; i < vec_scrolls_coords.size(); ++i) {
        for (size_t j = 0; j < vec_scrolls_coords[i].size(); ++j) {
            vec_scrolls_coords[i][j] = 0;
        }
    }

    for (size_t i = 0; i < vec_init_scrolls_coords.size(); ++i) {
        for (size_t j = 0; j < vec_init_scrolls_coords[i].size(); ++j) {
            vec_init_scrolls_coords[i][j] = false;
        }
    }
}

#ifndef __SCREEN_H__
#define __SCREEN_H__

#include <map>
#include <vector>
#include <TFT_eSPI.h>  // by Bodmer 2.5.43, user config 206

// Latin-1 (U+0020-U+00FF) versions of TFT_eSPI's FreeSansBold fonts, see tools/fontconvert.py
#include "fonts/FreeSansBold12pt8b.h"
struct ScreenEntity {
  String right_txt;  // Line name 2, 72, D etc.
  String left_txt;
  std::vector<String> lines;
  bool is_barrier_free;
  bool has_folding_ramp;
  bool is_airport;
};

enum ScrollState { WAIT_BEFORE, SCROLLING, WAIT_AFTER };

/**
 * @brief The `Screen` class represents a screen with multiple rows, each
 * displaying text and countdown information.
 *
 * This class is designed for use with TFT displays and provides methods for
 * setting and drawing text on each idx_row, as well as managing scrolling text
 * and drawing separator lines.
 */
class Screen {
    public:
        static Screen& getInstance();

        // Delete copy constructor and assignment operator
        Screen(const Screen&) = delete;
        void operator=(const Screen&) = delete;

        BaseType_t acquire();

        void release();

       /**
       * @brief Sets the number of rows and of text lines per row, clears the screen
       * if either changes.
       *
       * @param cnt_rows The number of rows on the screen.
       * @param cnt_text_lines The number of text lines next to the line name in each
       * row.
       */
       void SetLayout(int cnt_rows, int cnt_text_lines);

       void SetRows(const std::vector<ScreenEntity>& vec_screen_entity);

       /**
       * @brief Sets the content for a specific idx_row on the screen and updates
       * its display.
       *
       * @param monitor The `Monitor` object containing the text and countdown
       * information for the idx_row.
       * @param idx_row The idx_row index to set the content for.
       */
       void DrawRow(const ScreenEntity& monitor, int idx_row);

       /**
       * @brief Prepares UTF-8 text from the APIs for the Latin-1 display fonts.
       *
       * Latin-1 characters (ä, ö, ü, ß, é, ...) are kept as UTF-8, TFT_eSPI decodes them
       * when drawing. Common typographic characters outside Latin-1 (dashes, curly quotes,
       * ellipsis, euro sign) are replaced by ASCII equivalents, non-breaking spaces become
       * regular spaces and any other character the fonts cannot draw is dropped.
       *
       * @param input UTF-8 encoded text.
       *
       * @return UTF-8 text that only contains characters up to U+00FF.
       */
       static String NormaliseText(const String& input);

       /**
       * @brief Appends a Unicode code point to a string as UTF-8.
       */
       static void AppendUtf8(String& output, uint32_t codepoint);

       int GetNumberRows();

       void DrawCenteredText(const String& text);

       void clear();

    private:
        explicit Screen(TFT_eSPI& tft, int cnt_rows, int cnt_text_lines);

        /**
       * @brief Draws the countdown text on the screen for a specific idx_row.
       *
       * @param countdown The countdown text to be displayed.
       * @param idx_row The idx_row index where the countdown text should be drawn.
       * @param p_font The pointer to the p_font to be used for rendering the text.
       */
        void DrawCountdown(const String& countdown, int idx_row, const GFXfont* pFont) const;

        /**
       * @brief Draws the name text on the screen for a specific idx_row.
       *
       * @param name The name text to be displayed.
       * @param idx_row The idx_row index where the name text should be drawn.
       * @param p_font The pointer to the p_font to be used for rendering the text.
       */
        void DrawName(const String& name, int row, const GFXfont* pFont) const;

        /**
       * @brief Sets and draws the middle lines and text content for a specific
       * idx_row on the screen.
       *
       * @param vec_text_lines The vector of text lines to be displayed in the idx_row.
       * @param vec_icon_wheelchair The vector of wheelchairs to be displayed in the idx_row.
       * @param idx_row The idx_row index where the text content should be set and
       * drawn.
       */
        void DrawMiddleText(const std::vector<String>& vec_text_lines, bool is_barrier_free,  bool has_folding_ramp, bool is_airport, int idx_row);
        /**
       * @brief Draws text on a sprite and pushes it to the screen at the specified
       * coordinates.
       *
       * @param text The text to be drawn on the sprite.
       * @param x The X-coordinate where the text should be drawn.
       * @param y The Y-coordinate where the text should be drawn.
       * @param p_font The pointer to the p_font to be used for rendering the text.
       */
        void DrawTextOnSprite(const String& text, int x, int y, const GFXfont* p_font, int px_max_width) const;

        /**
       * @brief Draws separator lines between rows on the screen.
       */
        void drawLines() const;

        static inline void drawThickLine(TFT_eSprite &s, int x0, int y0, int x1, int y1, int thickness, uint16_t color);

        void drawWheelchairIcon(TFT_eSprite &s, int x, int y, int size, uint16_t color, bool has_underline);

        /**
       * @brief Sets the maximum px_width of the name text in pixels.
       *
       * @param px_w Width of the name text in pixels to compare with the current
       * maximum.
       */
        void SetMaxNameTextWidth_px(int px_w);

        /**
       * @brief Sets the maximum px_width of the countdown text in pixels.
       *
       * @param px_w The px_width of the countdown text in pixels to compare with
       * the current maximum.
       */
        void SetMaxCountdownTextWidth_px(int px_w);

        /**
       * @brief Gets the maximum px_width of the countdown text in pixels.
       *
       * @return The maximum px_width of the countdown text in pixels.
       */
        int GetMaxCountdownTextWidth_px() const;

        /**
       * @brief Gets the maximum px_width of the name text in pixels.
       *
       * @return The maximum px_width of the name text in pixels.
       */
        int GetMaxNameTextWidth_px() const;

        /**
       * @brief Height of a row's text block, from the top of the first line to the
       * baseline of the last line.
       */
        int TextBlockHeight_px() const;

        /**
       * @brief Y coordinate of the sprite of a text line, the line name uses line 0.
       */
        int TextLineY_px(int idx_row, int idx_line) const;

        /**
       * @brief Y coordinate of the countdown sprite, on the baseline of the row's last text line.
       */
        int CountdownY_px(int idx_row, const GFXfont* p_font) const;

        /**
       * @brief Y coordinate of the separator line above a row (idx_row >= 1).
       */
        int SeparatorY_px(int idx_row) const;

        /**
       * @brief Height of the font above the baseline, where drawString puts the baseline.
       */
        int CalculateFontAscent_px(const GFXfont* p_font) const;

        /**
       * @brief Calculates the px_width of a text string using the specified p_font.
       *
       * @param p_font The p_font used for rendering the text.
       * @param str The text string to calculate the px_width for.
       *
       * @return The px_width of the text string in pixels.
       */
        int CalculateFontWidth_px(const GFXfont* p_font, const String& str) const;

        /**
       * @brief Calculates the height of the text when rendered using the specified
       * p_font.
       *
       * This function creates a temporary sprite, sets the provided p_font, and
       * then retrieves the p_font height.
       *
       * @param p_font The p_font used for rendering the text.
       *
       * @return The height of the text when rendered with the specified p_font in
       * pixels.
       */
        int CalculatefontHeight_px(const GFXfont* p_font) const;

        void SetMinTextSprite_px(int px_min);
     
        TFT_eSPI& _tft;
        SemaphoreHandle_t internal_mutex;
        ///< The maximum px_width of the name text in pixels.
        int px_max_width_name_text;
        ///< The maximum px_width of the countdown text in pixels.
        int px_max_width_countdown_text;
        ///< The px_width bewwen tables.
        int px_separate_line_height;
        ///< The px_width bewwen tables.
        int px_margin_lines;
        ///< The number of rows on the screen.
        int cnt_rows;
        ///< The number of lines of text that can be displayed in each idx_row.
        int number_text_lines;
        ///< The margin value for text and components.
        const int px_margin;
        ///< Coordinates for text scrolling in each idx_row.
        std::vector<std::vector<int>> vec_scrolls_coords;
        std::vector<std::vector<bool>> vec_init_scrolls_coords;
        std::vector<std::vector<ScrollState>> scroll_states;
        std::vector<std::vector<uint32_t>> scroll_timestamps;
        ///< Middle text drawn last in each row, scrolling restarts when it changes.
        std::vector<String> last_middle_text;
        int px_min_text_sprite;
        mutable std::map<const GFXfont*, int> font_height_cache;
        mutable std::map<const GFXfont*, int> font_ascent_cache;

    public:
        void FullResetScroll();
};

#endif // __SCREEN_H_
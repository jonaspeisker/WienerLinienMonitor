#ifndef __STRINGS_H__
#define __STRINGS_H__

#include <WString.h>

/**
 * @struct StringDatabase
 *
 * @brief A utility struct for managing string prompts and instructions.
 */
struct StringDatabase {
private:
   /**
     * @brief The prompt for finding RBL/Stop ID.
     */
   const static constexpr char* RBLPrompt =
      "<br><b>Wiener Linien</b><br>"
      "<b><i>Stop ID (RBL)</i></b><br>"
      "Find your RBLs on <a href='https://till.mabe.at/rbl/' target='_blank' title='RBL Search'>https://till.mabe.at/rbl/</a> "
      "and enter them as a comma-separated list.<br>"
      "Optionally hide departures you cannot catch anymore by adding the minimum minutes in brackets.<br>"
      "<i>Examples</i>: \"49\", \"1354,4202\", \"1354(2),4202\"";

    const static constexpr char* EVAPrompt =
      "<br><b>ÖBB</b><br>"
      "<b><i>Station ID (EVA)</i></b><br>"
      "Find your EVA/IBNR on <a href='https://www.michaeldittrich.de/ibnr/online.php' target='_blank' title='EVA/IBNR Search'>https://www.michaeldittrich.de/ibnr/online.php</a>.<br>"
      "Optionally add the minimum minutes in brackets to hide departures you cannot catch anymore.<br>"
      "<i>Examples</i>: \"810027\", \"810027(5)\"";

   /**
     * @brief The prompt for filtering lines.
     */
   const static constexpr char* RBLFilterPrompt =
      "<b><i>Lines (optional)</i></b><br>"
      "Enter comma-separated list of lines.<br>"
      "<i>Examples</i>: \"43\", \"D,2\"";

   const static constexpr char* EVAFilterPrompt =
      "<b><i>Lines (optional)</i></b><br>"
      "Enter comma-separated list of lines.<br>"
      "Optionally add a comma-separated list of destinations in brackets.<br>"
      "Destination matching ignores case and spaces and is partial against what is shown on the screen. "
      "Some destinations are abbreviated so for \"Wr.Neustadt Hbf\" filtering by \"neustadt\" works, but \"Wiener Neustadt\" does not.<br>"
      "<i>Examples</i>: \"S2\", \"S45,S3\", \"S2(Mödling),REX1(neustadt)\"";

   const static constexpr char* ActiveTimePrompt =
      "<br><b>Active Time (optional)</b><br>"
      "Go into power saving mode outside of specified times. "
      "Enter days (Mo, Tu, We, Th, Fr, Sa, Su) and full hours, multiple times comma-separated. "
      "Without days a time applies every day. If empty, the device is always active.<br>"
      "A long press on the dimming button overrides this until the next start or end.<br>"
      "<i>Examples</i>: \"6-10\", \"Mo-Fr 6-10, Sa-Su 8-12\", \"Mo,We,Fr 16-19\"";

   const static constexpr char* IconsPrompt =
      "<br><b>Show Icons</b><br>"
      "Show a wheelchair icon for barrier-free vehicles and an airplane icon for trains to the airport after the destination."
      " The icons take up space, so the destination scrolls more often."
      "<br>&nbsp;&nbsp;0=Off (Default)"
      "<br>&nbsp;&nbsp;1=On";

  public:
  /**
     * @brief Get the Wi-Fi SSID string.
     * @return The Wi-Fi SSID string.
     */
  static String GetWiFissid();

  /**
     * @brief Get the RBL/Stop ID prompt.
     * @return The RBL/Stop ID prompt.
     */
  static String GetRBLPrompt();

  static String GetEVAPrompt();

  /**
     * @brief Get the line filter prompt.
     * @return The line filter prompt.
     */
   static String GetRBLFilterPrompt();

   static String GetEVAFilterPrompt();

   static String GetIconsPrompt();

   static String GetActiveTimePrompt();
};

#endif // __STRINGS_H__

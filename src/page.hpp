#pragma once
#include <string>
#include <string_view>

namespace ravel {
// The viewer's embedded data (docs/VIEWER.md): the ravel-viewer-data JSON with every file text stored
// once in "strings" and referenced by index, since most policies give identical files at every delay.
// Returned as compact JSON with '<', '>' and '&' written as <, > and &. Those characters
// can only occur inside JSON strings, so the result is equivalent JSON that cannot end the <script>
// element holding it. Throws std::invalid_argument for anything but ravel-viewer-data version 1.
std::string page_data_json(std::string_view viewer_data_json);

// The single static viewer page. The template must contain each of @CSP@, @STYLE@, @SCRIPT@ and @DATA@
// exactly once, with @CSP@ first, since a meta policy does not apply to content before it. @STYLE@ and
// @SCRIPT@ become the given text, @DATA@ becomes page_data_json, and @CSP@ becomes a policy that allows
// nothing but this style and this script, by their SHA-256 hash-sources, and fonts from the page's own
// origin (docs/assets/fonts/). Throws std::invalid_argument
// if a marker is missing, repeated or out of order, or if the style or script contains text that would
// end its element early ("</style", "</script", "<script", "<!--", in any case).
std::string build_page(std::string_view template_html, std::string_view style, std::string_view script,
                       std::string_view viewer_data_json);
}

#pragma once

namespace trinity {

enum class Language { English, Portuguese };

// What the player chose. Set by main() only.
inline Language language = Language::English;

// Both texts sit where they are used, so that none is left without its translation.
inline const char* say(const char* english, const char* portuguese) { return language == Language::Portuguese ? portuguese : english; }

}  // namespace trinity

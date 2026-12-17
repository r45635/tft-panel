// The string table (src/app/i18n_strings.inc): every French string is there, takes the same printf
// arguments and has as many lines as its English, and the table reaches screens and pages.
#include <app/i18n.h>
#include <unity.h>

#include <string>
#include <vector>

using i18n::Lang;

void setUp() { i18n::setLang(Lang::En); }
void tearDown() {}

// The printf conversions of a string, in order: "%s at %d %%" -> {"%s", "%d"}.
static std::vector<std::string> conversions(const char *s) {
    std::vector<std::string> out;
    for (const char *p = s; *p; p++) {
        if (*p != '%') continue;
        const char *start = p++;
        if (*p == '%') continue;
        while (*p && !strchr("sdiufxXc", *p)) p++;
        out.push_back(std::string(start, p - start + 1));
        if (!*p) break;
    }
    return out;
}

static int lines(const char *s) {
    int n = 1;
    for (; *s; s++) n += *s == '\n';
    return n;
}

// Identical in both languages on purpose.
static const char *const SAME[] = {"Zone", "QR code", "Cyan", "Magenta", "Olive", "Wi-Fi  %s",
                                   "English\nFrançais", "Volume  -  %s", "Instrumental", "Excellent", "Volume"};

void test_every_string_has_french_with_the_same_arguments_and_items() {
    for (int id = 0; id < (int)i18n::S::Count; id++) {
        const char *en = i18n::raw(id, Lang::En), *fr = i18n::raw(id, Lang::Fr);
        char what[96];
        snprintf(what, sizeof what, "id %d \"%.60s\"", id, en);
        TEST_ASSERT_TRUE_MESSAGE(*en && *fr, what);
        // A wrong argument list reads the stack: a crash in one language only. Page rows are not
        // printf formats (their %VERSION% is a template token).
        if (!i18n::pageName(id)) TEST_ASSERT_TRUE_MESSAGE(conversions(en) == conversions(fr), what);
        // Dropdown choices (time zones, sleep delays) are picked by position.
        TEST_ASSERT_EQUAL_INT_MESSAGE(lines(en), lines(fr), what);
        bool same = false;
        for (const char *s : SAME) same |= !strcmp(en, s);
        TEST_ASSERT_TRUE_MESSAGE(same == !strcmp(en, fr), what);
        TEST_ASSERT_NULL_MESSAGE(strchr(fr, '\''), what);
        for (const char *bad : {" ?", " !", " :", " ;", " »", "« ", " %%", "..."})
            TEST_ASSERT_NULL_MESSAGE(strstr(fr, bad), what);
    }
}

// The settings screen picks a time zone by its line in TzNames.
void test_every_time_zone_has_a_name() {
    TEST_ASSERT_EQUAL_INT(11, lines(tr(i18n::S::TzNames)));
}

void test_the_chosen_language_fills_screens() {
    TEST_ASSERT_EQUAL_STRING("Settings", tr(i18n::S::Settings));
    TEST_ASSERT_EQUAL_STRING("Install v1.2.0", i18n::fmt(i18n::S::FwInstall, "v1.2.0").c_str());
    i18n::setLang(Lang::Fr);
    TEST_ASSERT_EQUAL_STRING("Réglages", tr(i18n::S::Settings));
    TEST_ASSERT_EQUAL_STRING("Installer v1.2.0", i18n::fmt(i18n::S::FwInstall, "v1.2.0").c_str());
    TEST_ASSERT_EQUAL_STRING("Chaleur 40 %", i18n::fmt(i18n::S::WarmthValue, 40).c_str());
    // A string asked for in another language than the panel's (the language confirmation).
    TEST_ASSERT_EQUAL_STRING("Switch to English?", tr(i18n::S::LanguageTitle, Lang::En));
}

void test_a_page_template_is_filled_in_the_chosen_language() {
    i18n::setLang(Lang::Fr);
    String page = "<html lang=\"%PgLang%\"><button>%PgSave%</button><h1>%PgUpHeading%</h1>";
    i18n::fillPage(page);
    // Its own tokens (%NAME%) are left for the code that knows them.
    TEST_ASSERT_EQUAL_STRING("<html lang=\"fr\"><button>Enregistrer</button><h1>Mettre à jour %NAME%</h1>", page.c_str());
}

// What the English-only build (I18N_PAGE) does to a template, at compile time.
void test_the_english_only_build_fills_a_template_at_compile_time() {
    static constexpr char tpl[] = "<html lang=\"%PgLang%\">%NAME%<p style=\"width:100%\"><button>%PgSave%</button>";
    constexpr auto filled = i18n::detail::fillEnglish<i18n::detail::filledSize(tpl)>(tpl);
    TEST_ASSERT_EQUAL_STRING("<html lang=\"en\">%NAME%<p style=\"width:100%\"><button>Save</button>", filled.data());
    TEST_ASSERT_EQUAL(sizeof "<html lang=\"en\">%NAME%<p style=\"width:100%\"><button>Save</button>", filled.size());
}

// A firmware sent from the page has no version yet: its lines are whole sentences in each language.
void test_a_firmware_sent_from_the_page_reads_whole_in_each_language() {
    TEST_ASSERT_EQUAL_STRING("Receiving the firmware you sent... 42 %", i18n::fmt(i18n::S::FwReceiving, 42).c_str());
    i18n::setLang(Lang::Fr);
    TEST_ASSERT_EQUAL_STRING("Réception du logiciel envoyé… 42\u00a0%", i18n::fmt(i18n::S::FwReceiving, 42).c_str());
    TEST_ASSERT_EQUAL_STRING("Installation du logiciel envoyé\nNe débranchez pas le panneau", tr(i18n::S::OtaUpdatingSent));
}

// Day and month names are lines of one string, picked by number.
void test_a_list_string_gives_its_lines_by_number() {
    TEST_ASSERT_EQUAL_STRING("Saturday", i18n::item(i18n::S::DayNames, 6).c_str());
    TEST_ASSERT_EQUAL_STRING("January", i18n::item(i18n::S::MonthNames, 0).c_str());
    TEST_ASSERT_EQUAL_STRING("", i18n::item(i18n::S::MonthNames, 12).c_str());
    i18n::setLang(Lang::Fr);
    TEST_ASSERT_EQUAL_STRING("samedi", i18n::item(i18n::S::DayNamesInLine, 6).c_str());
    TEST_ASSERT_EQUAL_STRING("décembre", i18n::item(i18n::S::MonthNames, 11).c_str());
    TEST_ASSERT_EQUAL_STRING("déc.", i18n::item(i18n::S::MonthShort, 11).c_str());
    for (i18n::S list : {i18n::S::DayNames, i18n::S::DayNamesInLine})
        TEST_ASSERT_EQUAL_INT(7, lines(i18n::raw((int)list, Lang::Fr)));
    for (i18n::S list : {i18n::S::MonthNames, i18n::S::MonthShort})
        TEST_ASSERT_EQUAL_INT(12, lines(i18n::raw((int)list, Lang::Fr)));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_every_string_has_french_with_the_same_arguments_and_items);
    RUN_TEST(test_every_time_zone_has_a_name);
    RUN_TEST(test_the_chosen_language_fills_screens);
    RUN_TEST(test_a_page_template_is_filled_in_the_chosen_language);
    RUN_TEST(test_the_english_only_build_fills_a_template_at_compile_time);
    RUN_TEST(test_a_firmware_sent_from_the_page_reads_whole_in_each_language);
    RUN_TEST(test_a_list_string_gives_its_lines_by_number);
    return UNITY_END();
}

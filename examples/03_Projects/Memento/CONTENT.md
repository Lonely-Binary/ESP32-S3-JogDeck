# Memento's words

Everything Memento says is in two plain text files. Change them with any text editor, run one command,
and flash again. No C++ needed.

| File | Holds |
|---|---|
| `content/lines.txt` | our own lines, in groups (about 560) |
| `content/quotes.txt` | public-domain quotations, each with its author and where it is from (81) |
| `content/life_expectancy.csv` | life expectancy by country and sex, the Christmas and Lunar New Year seasons, Mother's and Father's Day |
| `content/lunar_new_year.csv` | the first day of each Lunar New Year, 2026 to 2040 |

After a change, from the sketch folder:

```bash
python3 tools/make_content.py "Oswald[wght].ttf"
```

It writes `Content.h`, `ContentData.h` and `Life.h`. Every line is measured with the font JogDeck draws
it in; a line that does not fit stops the script with its line number, so shorten it and run again. It
needs Pillow (`pip install pillow`, with libraqm, as on most systems) and Oswald from
https://fonts.google.com/specimen/Oswald.

## How a line is written

```text
## home
Call your mum this week. Just to hear her voice.
@weekend Saturday. Is there someone you could visit?
@night @afterlow You got through today. That is enough.
```

- `## name` starts a group; every line after it belongs to that group.
- One line of text per line, sentence case (the screen shows capitals). Lines starting with `# ` are notes.
- `@tag` in front: the line is only shown when that tag is true now (all of them, if there are several).
  A tagged line is also six times as likely to be picked when it is true, so the moment speaks first.
- TODAY'S WORDS fits one line of about 30 letters in big type, two lines of about 45 letters each, or three
  smaller lines (about 130 letters). Quotes may fill two pages.

### The groups on TODAY'S WORDS

| Group | Shown as | What it is for |
|---|---|---|
| `home` | ABOUT HOME | parents, children, partners, friends; calling, visiting, listening |
| `you` | LOOK AFTER YOU | sleep, food, walks, breaks, being kind to yourself |
| `hard` | FOR A HARD DAY | comfort on a bad day: losing a job, a child's bad results, snapping at someone, grief, feeling alone |
| `journey` | THE JOURNEY | perspective: time, small days that make a life, what matters |
| `kind` | KINDNESS | gratitude and kindness to others |
| `courage` | COURAGE | starting, trying, asking, beginning again |
| `evening` | TONIGHT | evening thoughts (18:00 to 22:00) |
| quotes | — AUTHOR | from `quotes.txt` |

The person's own lines (settings page, "Your own lines") are mixed in and shown as FOR YOU, FROM YOU.

### The other groups (one a day, picked by the date)

`morning_q` the morning question; `morning_a` the answer after pressing; `evening_q` the evening question;
`evening_good` / `evening_okay` / `evening_low` the reply after saving a face; `card_summers`,
`card_weekends`, `card_newyears`, `card_visits` the line under each MORE card; `seen_*` the same in gentle
mode (YOU HAVE SEEN); `wish_day`, `wish_week`, `wish_birthday`, `wish_newyear` the milestone wishes.

### Tags

| Tag | True when |
|---|---|
| `night` | 22:00 to 05:00 |
| `late` | a workday, 19:00 to 22:00 |
| `morning` | 05:00 to 11:00 |
| `weekend` / `monday` / `friday` | Saturday or Sunday / Monday before 18:00 / Friday afternoon |
| `desk` | the wheel has been used in four or more hours today (a long day at the desk) |
| `afterlow` | yesterday's evening was LOW, or two of the last three |
| `visits` | "Visits home a year" is filled in |
| `left` | gentle mode is off (lines that speak of the time left) |
| `help` | "Now and then, a line about talking to someone" is on (on by default) |
| `christmas` | 15 to 26 December, in countries with `christmas` = 1 |
| `newyear` | 27 December to 3 January |
| `lunar` | ten days before to three days after Lunar New Year, in countries with `lunar` = 1 |
| `mothers` / `fathers` | the week before Mother's / Father's Day in the chosen country |
| `birthday` | the three days before the birthday, and the day itself |
| `summer` / `winter` / `spring` / `autumn` | the season in the chosen city (none near the equator) |

### How a line is chosen

A new line for each part of the day (day 05:00, evening 18:00, night 22:00), or when the wheel is pressed
on TODAY'S WORDS. A line is never shown twice until every line of its group that fits the moment has been
shown, so with this many lines a repeat takes months. The groups are weighed by the moment: more about home
at weekends and before family days, more looking after yourself late at night or after a long desk day,
more comfort after a low evening, evening thoughts only in the evening.

## Tone

Memento is a warm friend, not a coach and not a philosopher.

- Short and specific: "Call your dad. Ask him about his week." rather than "Cherish your loved ones."
- Kind, never guilty. Never "you are wasting your life". Never fear.
- For hard days: comfort, not advice, and no "everything happens for a reason". It is all right not to be
  all right.
- No death dates, no countdowns in seconds, no skulls or hourglasses, nothing red. Gentle mode leaves out
  every line tagged `left`.
- Now and then (tag `help`): "talk to someone". The settings page links to Befrienders Worldwide's
  directory of helplines (https://befrienders.org/find-support-now/) and says to call the local emergency
  number in danger. No phone numbers in the firmware, no medical or diagnostic words, and a help line never
  shares a screen with the time left.

## Quotations: the rules

Memento is sold, so every quotation must be free to use in a product everywhere it is sold.

1. Public domain only: the author died long ago, and so did the translator (or it is our own translation).
   Popular modern translations are often still under copyright in countries with life + 70 years: Seneca's
   Gummere (died 1969) and Basore translations are. For Seneca we translate the Latin ourselves; the Latin
   words are given in the source column.
2. Checked in the original text (Project Gutenberg, Wikisource, The Latin Library), not in a quotation
   website. Many famous quotes are misattributed; those were dropped, for example "Nature does not hurry"
   (not in Legge's Laozi), "It does not matter how slowly you go" (not in Legge's Analects), "Keep your face
   to the sunshine" (not Whitman) and "Finish each day and be done with it" (no reliable source for Emerson).
3. The text as the source has it. A shortened quote says "(shortened)" or "(part of a sentence)" in the
   source column, and the words it keeps are the author's words, in the author's order.
4. Not used: scripture, Rumi (the public-domain translations are mostly devotional), translators whose
   death year we could not confirm, and anyone who died less than 70 years ago.
5. No modern writers, songwriters or bloggers, not even "inspired by" lines close to theirs. Our own lines
   in `lines.txt` are written for Memento; ideas came from research on what people regret, loneliness and
   time with family, never from someone else's wording.

## Life expectancy

`content/life_expectancy.csv`: life expectancy at birth, 2024, women and men, from the World Bank World
Development Indicators (SP.DYN.LE00.FE.IN, SP.DYN.LE00.MA.IN, data mostly from the UN World Population
Prospects), licensed CC BY 4.0 (https://datacatalog.worldbank.org/public-licenses), which allows
commercial use. Not WHO's Global Health Observatory: its terms do not allow commercial use.

It is an average for everyone born now, not a forecast for one person. The years still ahead at your age
are worked out from it with a Gompertz curve (see `yearsAhead()` in `Memento.ino`), because life expectancy
at birth minus your age is too little for an adult. The settings page lets anyone type their own number,
and gentle mode shows no years ahead at all.

To add a country: a line with its name, ISO code, the two numbers, `christmas` and `lunar` (1 or 0) and the
Mother's and Father's Day rules (`nth 5 2 sun` = second Sunday of May, `last 5 sun`, `fixed 5 10`,
`easter -21` = three weeks before Easter, `france`, or `-`).

## Font

Oswald by Vernon Adams and the Oswald Project Authors, SIL Open Font License 1.1
(https://openfontlicense.org), drawn into `Fonts.h` by `tools/make_fonts.py`.

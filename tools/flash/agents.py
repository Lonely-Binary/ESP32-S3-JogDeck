#!/usr/bin/env python3
"""AGENTS.md is the one source of the JogDeck guide for AI assistants. This script derives everything else from it.

  python3 tools/flash/agents.py            rewrite the "Build your own idea with AI" block in README.md
  python3 tools/flash/agents.py --check    exit 1 if README.md is out of date (nothing is written)

build.py also imports it to put llms.txt (all of AGENTS.md) and ai.json (the short guide and the example
requests, for the tabs on the page) into the Pages site.
"""
import json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
AGENTS = os.path.join(ROOT, 'AGENTS.md')
README = os.path.join(ROOT, 'README.md')
START, END = '<!-- ai-box:start -->', '<!-- ai-box:end -->'

# What goes before the short guide and after it, when someone copies it into a chat
INTRO = 'Help me make a program for my JogDeck.'
ASK = '## My request'
GUIDE = '## The JogDeck hardware guide (follow it exactly)'
PLACEHOLDER = '<describe your idea here>'


def read():
    return open(AGENTS, encoding='utf-8').read()


def short_guide(text=None):
    """The part between the ai-prompt markers: self-contained, works pasted into any chat."""
    text = text or read()
    m = re.search(r'<!-- ai-prompt:start -->\n(.*?)\n<!-- ai-prompt:end -->', text, re.S)
    if not m:
        sys.exit('AGENTS.md: the ai-prompt markers are missing')
    return m.group(1).strip()


def examples(text=None):
    """The bullets of "### Example requests": [{'title', 'text'}]."""
    text = text or read()
    m = re.search(r'^### Example requests\n(.*?)(?=^#|\Z)', text, re.S | re.M)
    out = []
    for line in (m.group(1) if m else '').splitlines():
        b = re.match(r'- \*\*(.+?)\*\*: (.+)', line.strip())
        if b:
            out.append({'title': b.group(1), 'text': b.group(2).strip()})
    if not out:
        sys.exit('AGENTS.md: no "### Example requests" bullets found')
    return out


def prompt(request):
    """What one copy holds: the request first (easy to see and edit), then the short guide."""
    return f'{INTRO}\n\n{ASK}\n\n{request}\n\n{GUIDE}\n\n{short_guide()}\n'


def llms_txt():
    """llms.txt on the Pages site: AGENTS.md as it is, without the two markers."""
    return re.sub(r'<!-- ai-prompt:(start|end) -->\n', '', read())


def ai_json():
    return {'intro': INTRO, 'ask': ASK, 'guideTitle': GUIDE, 'guide': short_guide(), 'placeholder': PLACEHOLDER,
            'examples': examples()}


PAGE = 'https://lonely-binary.github.io/ESP32-S3-JogDeck/'

# The short copy box in README.md: one link to the guide, one line of idea
README_IDEA = 'snake, UP/DOWN turn, press pauses.'
# The idea table: (emoji, name, one line). The first five are the example requests in AGENTS.md.
README_IDEAS = [
    ('🐍', 'Snake', 'UP/DOWN turn, best score kept'),
    ('🎲', 'Dice', 'press to roll, with a rattle'),
    ('🌡️', 'City temperature', 'live, in big numbers'),
    ('⏳', 'Countdown timer', 'beeps and flashes at zero'),
    ('⚡', 'Reaction game', 'press when it turns green'),
    ('🥁', 'Metronome', 'UP/DOWN set the tempo'),
    ('🎹', 'Tiny piano', 'pick a note, press to play'),
    ('🐣', 'Pocket pet', 'feed it, it sleeps when you do'),
]


def readme_block():
    """README: a two-line copy box (link to llms.txt + idea), an idea table, a button to the full prompt builder."""
    lines = [START,
             '## Build your own idea with AI',
             '',
             'Paste this into ChatGPT, Gemini or any AI chat, and swap the second line for your own idea:',
             '',
             '```text',
             f'Read {PAGE}llms.txt',
             f'then write a JogDeck Arduino program: {README_IDEA}',
             '```',
             '',
             '<table>']
    for r in range(0, len(README_IDEAS), 2):
        lines.append('<tr>')
        for em, name, what in README_IDEAS[r:r + 2]:
            lines.append(f'<td width="50%">{em} <b>{name}</b>: {what}</td>')
        lines.append('</tr>')
    lines += ['</table>',
              '',
              f'<p align="center"><a href="{PAGE}#ai"><img src="docs/images/ai-prompt-builder.svg" '
              'alt="Open the AI prompt builder" width="460"></a></p>',
              '',
              '<p align="center">AI can\'t open links? The builder copies your idea <b>with the whole guide</b>, ready to paste.<br>',
              f'<b>New to Arduino?</b> <a href="{PAGE}#ai-start-from-zero">Start from zero</a>: an AI walks you through setup, one step at a time.<br>',
              '<sub>Codex, Cursor and Copilot read <a href="AGENTS.md">AGENTS.md</a> by themselves.</sub></p>',
              '',
              END]
    return '\n'.join(lines)


def updated_readme():
    text = open(README, encoding='utf-8').read()
    if START not in text or END not in text:
        sys.exit('README.md: the ai-box markers are missing')
    a, b = text.index(START), text.index(END) + len(END)
    return text[:a] + readme_block() + text[b:], text


def main():
    new, old = updated_readme()
    if '--check' in sys.argv:
        if new != old:
            print('README.md is out of date: run python3 tools/flash/agents.py')
            return 1
        print('README.md is up to date')
        return 0
    if new != old:
        open(README, 'w', encoding='utf-8').write(new)
        print('README.md updated')
    else:
        print('README.md already up to date')
    return 0


if __name__ == '__main__':
    sys.exit(main())

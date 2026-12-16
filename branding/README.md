# Tapestry brand

![Tapestry style sheet](style-sheet.png)

**Tapestry** comes from "tap a story": you tap a card or a figure on the player and hear a story. The tagline is **Tap a story.**

## Logo

An open storybook with one thread woven through it, over one page and under the other: stories, woven together. The wordmark is Nunito, split by weight into **tap**estry.

| File | Use |
|---|---|
| `logo/tapestry-lockup-colour.svg` | Main logo on light backgrounds (Oat or white) |
| `logo/tapestry-lockup-reversed.svg` | Main logo on Night Indigo or other dark backgrounds |
| `logo/tapestry-lockup-black.svg` | One colour, for print, engraving or a single-colour 3D print |
| `logo/tapestry-symbol-*.svg` | The book and thread alone: colour, reversed, black, white |
| `logo/tapestry-app-icon-ios.svg` | iOS app icon (rounded tile) |
| `logo/tapestry-app-icon-square.svg` | Square tile, for Android and anything that applies its own mask |
| `logo/tapestry-app-icon-maskable.svg` | Android adaptive / PWA maskable icon (extra safe area) |
| `icons/` | Rendered PNGs and `favicon.ico` for the player's web page and the app |

Keep clear space around the symbol of at least the height of the book's spine dip, and don't use the symbol smaller than 24 px. At 16 px the thread and book start to merge, so the favicon is a stop-gap until a simplified small-size version is drawn.

The over-and-under gaps in the weave are SVG masks. They render correctly in browsers and on GitHub; to edit the logo in a vector tool or send it to print, convert the masks to solid outlines first.

## Colour (Bedtime)

| Name | Hex | Role |
|---|---|---|
| Night Indigo | `#2C2A6B` | Primary: logo, headers, the player |
| Saffron | `#F5B83D` | Accent: the thread, highlights, the play button |
| Oat | `#F7F0E3` | Paper: backgrounds, cards |
| Lilac | `#B9B1F2` | Soft: illustration, selected states |
| Ink | `#1C1B33` | Text |

`tokens.css` has these as CSS custom properties for the player's web page and the app.

## Type

- **Fraunces** (soft axis on) for headings: a storybook serif with rounded terminals.
- **Nunito** for body text, UI and the wordmark.

Both are free under the SIL Open Font License, so they can ship inside the firmware web UI and the app.

## UI icons

One rounded line style: 24 px grid, 2 px stroke, round caps and joins, to match the line weight of the logo.

## Still to do

- Expand strokes and masks into filled outlines for print masters.
- Draw a simplified 16 px favicon.
- Run a trademark search on the name and mark before a public release.

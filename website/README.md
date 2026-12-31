# website

A static site with no build step. Vercel serves this folder (see
`../vercel.json`). Preview it from the project root:

```sh
python3 -m http.server -d website
```

Holiday themes are in `assets/js/holiday.js` and `assets/css/holiday.css`. Keep
the holiday list in step with `holiday_today()` in `src/util/ui.c`. Preview one
with `?holiday=newyear`, or turn it off with `?holiday=none`.

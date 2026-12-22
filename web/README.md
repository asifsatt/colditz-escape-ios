# Colditz Escape for the web

The same engine as the iOS app, compiled to WebAssembly, in a page that works on phones, tablets and computers.

Build it with `pip install ziglang` and `python3 web/build.py`. The result is in `web/dist`: upload those files to any
static web host. On an iPhone, open the page in Safari and use Share, then Add to Home Screen.

Edit `web/page.html` and `web/files.c`, not the built page. Saved games stay in the browser.

"""Check local documentation, fragment targets and gallery assets offline."""
from html.parser import HTMLParser
from pathlib import Path
import re
from urllib.parse import unquote, urlsplit

root = Path(__file__).resolve().parents[1]


def check(source, reference):
    url = urlsplit(reference)
    if url.scheme or url.netloc:
        return
    path = (source.parent / unquote(url.path)).resolve() if url.path else source
    assert path.is_relative_to(root) and path.is_file(), (source.name, reference)
    if url.fragment and path.suffix == ".md":
        headings = re.findall(r"^#+ (.+)$", path.read_text(), re.MULTILINE)
        ids = [re.sub(r"[^\w -]", "", h.lower()).replace(" ", "-") for h in headings]
        assert url.fragment in ids, (source.name, reference)


class Assets(HTMLParser):
    def handle_starttag(self, tag, attrs):
        for key, url in attrs:
            if key in ("src", "href"):
                check(self.path, url)


for source in [root / "README.md", *root.glob("docs/*.md"), *root.glob("*/README.md")]:
    for reference in re.findall(r"\]\(([^)]+)\)", source.read_text()):
        check(source, reference)
for source in [root / "index.html", *(root / "web").glob("*.html")]:
    parser = Assets()
    parser.path = source
    parser.feed(source.read_text())
    parser.close()
print("Local documentation links and HTML assets passed")

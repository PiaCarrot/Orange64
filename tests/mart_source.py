"""Verify the three Mart inventories against a local copy of IslandWalker.

Run separately from the portable tests with python3 -B tests/mart_source.py
and an optional source directory argument. Never changes either project.
"""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/"tools"))
from bag_data import attributes, constants

source = Path(sys.argv[1]) if len(sys.argv) > 1 else Path.home()/"IslandWalker"
read = lambda name: (source/(name+".asm")).read_text(encoding="utf-8")
stock = (root/"src/mart.c").read_text(encoding="utf-8")
shops = read("data/items/marts")

def clerks(name):
    return re.findall(r"(?m)^\s*pokemart\s+MARTTYPE_STANDARD,\s*MART_(\w+)", read("maps/"+name+"IslandPokemart"))

assert clerks("Tangelo") == ["TANGELO"]
assert clerks("Mikan") == ["MIKAN", "X_ITEM"]
for key, name in (("TANGELO", "Tangelo"), ("MIKAN", "Mikan"), ("X", "XItem")):
    group = shops.split("\nMart"+name+":", 1)[1].split("\n\n", 1)[0]
    expected = re.findall(r"(?m)^\s*dw\s+(\w+)", group)
    assert len(expected) == int(re.search(r"\bdb\s+(\d+)", group)[1])
    row = stock.split("[SHOP_"+key+"]=", 1)[1].split("}", 1)[0]
    actual = re.findall(r"\bBAG_(\w+)", row)
    assert actual == expected, (name, actual, expected)

# Include the complete Sell side, down to zero-price items and TMs.
ids = constants(read("constants/item_constants"))
attrs = read("data/items/attributes")
labels = ("ItemAttributes1", "ItemKeyAttributes", "ItemBallAttributes", "ItemBerryAttributes",
          "ItemMedicineAttributes", "ItemValuableAttributes", "ItemTMAttributes", "ItemHMAttributes")
entries = [entry for label in labels for entry in attributes(attrs, label)]
game = (root/"src/bag_data.inc").read_text(encoding="utf-8")
rows = re.findall(r'\) BAG_(\w+), (\d+), BAG_\w+, [^,]+, (true|false),', game)
assert len(entries) == len(rows) == len(ids)-1
for name, fields, current in zip(list(ids)[1:], entries, rows):
    key, price, sellable = current
    assert key == name and int(price) == int(fields[0]), (name, fields, current)
    assert (sellable == "true") == ("CANT_TOSS" not in fields[3]), (name, fields, current)

print(f"All three field clerks and {len(rows)} item prices and permissions match the source.")

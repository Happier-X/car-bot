---
name: taobao-cart
description: Use when the owner asks to buy something, find a product, or add/remove items in their Taobao shopping cart on this computer. Covers searching, choosing the right spec, clicking through Taobao's anti-automation checks, and verifying the cart without paying.
---

# Taobao cart

The owner buys parts for this project through Taobao in their own logged-in Edge. Never pay, never place an order. Adding to and removing from the cart are the whole job.

## Split the work

| Step | Tool | Why |
|---|---|---|
| Open pages, read listings, pick the spec | browser tool | fast, accurate, cheap |
| Click "加入购物车" / "删除" | computer use, real mouse | Taobao drops script-generated clicks |
| Check the order history for past purchases | browser tool | saves the owner from measuring things twice |

## Clicking

- DOM `.click()`, dispatched mouse event sequences, and keyboard Enter are usually **silently ignored** on 加入购物车 and 删除. Do not conclude the step failed from one attempt and do not keep retrying the same way.
- Real mouse events from computer use (`SendInput`) are accepted. Use them for the actual button press.
- **Add-to-cart sometimes lands late.** Before reporting failure, re-read the cart count and contents. More than once an earlier click had worked seconds later.
- **Delete needs a rendered, non-minimized window.** If Edge is minimized, screenshots come back blank and coordinates land nowhere. Restore the window first, or hand the four-second job to the owner in the app.
- New browser windows opened by automation may render blank (viewport 0×0). Prefer the owner's existing tab; if a stray window was opened, close it and say so.

## Verify before you speak

- Read the cart back after every change and report the actual contents, spec, price, and shipping per seller.
- Same-seller items share one shipping fee; say so when it changes the total.
- If the cart doesn't match what you intended, say that plainly instead of describing what you clicked.

## Choosing the part

- Match the spec to the exact hardware on hand: connector pitch (PH2.0 vs XH2.54), pin count, wire length, with/without header pins.
- Check the order history first — the spec string in a past order (e.g. `带线2P_2.0`) settles a measurement question.
- Prefer the shop the owner already bought from when shipping can be combined.

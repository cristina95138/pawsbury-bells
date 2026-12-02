# Paws Before Dawn

A cozy 3D two-cat co-op adventure that runs in the browser. Sunshine and Daydream team up to find
the pieces of the village bell, sneak into the old keep at night to recover a magpie's stolen
treasures, cross the Whispering Wood to bring the Moon Lantern from the windmill for the Moonlight
Festival, climb the Clocktower to restart the clock and bring the morning, rescue Mama Duck's
ducklings from frozen Frostfall Pond, and finally chase Jasper the jackdaw across the Old Town
rooftops to win back Sunshine's scarf.

Progress is saved in the browser. In an online game both players keep a copy, so either of you
can continue later.

## Play

- **One keyboard:** choose 1 on the title screen. Split screen, two players.
- **Online:** one player chooses 2 and reads out the 4-character code; the other chooses 3 and
  types it in. The host plays Sunshine, the friend plays Daydream. Online play connects the two
  browsers directly using [PeerJS](https://peerjs.com/), so a very strict network (some
  workplaces and schools) may block it.

| | Move | Jump | Interact | Turn camera |
|---|---|---|---|---|
| Sunshine | WASD | Space | F | Q / E |
| Daydream | Arrow keys | Enter | / | , and . |

Online, each player can use either set of keys. R puts crates in the current area back
where they started.

## Files

- `index.html`: the game (three.js scene, game logic and online play).
- `vendor/`: bundled copies of three.js r149 and PeerJS 1.5.4, both MIT licensed.
- `docs/`: the published website, built from `index.html` by `node build-site.js`.
  Rebuild it after changing the game.
- `unreal/`: the Unreal Engine 5 version, in progress. It builds its world from the same map
  (see [unreal/README.md](unreal/README.md)); the web version does not depend on it.
- `tools/export-level.js`: copies the map from `index.html` into the Unreal version.

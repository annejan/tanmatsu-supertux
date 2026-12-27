# Sounds and a tune in place of those of the release

SuperTux 0.1.3 was released under the GPL as a whole. Its `AUTHORS` says of the
sounds only "Royalty free CDROMs and FTP sites sounds", and the tune
`SALCON.MOD` says in itself that it has samples from a commercial CD. The
SuperTux Team replaced these files in later releases. This folder has their
replacements, under the names that 0.1.3 uses; `tools/make-pack.py` puts them
in `supertux.zip`.

They come from https://github.com/SuperTux/supertux. The words in quotes are
those of its file `data/AUTHORS`.

| File here | File there | Commit | Origin |
|---|---|---|---|
| `sounds/jump.wav`, `bigjump.wav` | the same | f0489c77d | "self-made by wansti" |
| `sounds/skid.wav` | the same | a253309e6 | "a self-made sound by wansti" |
| `sounds/distro.wav` | `coin.wav` | 644740c3c | "a self-made, almost identical sound by wansti" |
| `sounds/excellent.wav` | `grow.ogg` | a253309e6 | "self-made by wansti" |
| `sounds/herring.wav` | `invincible_start.ogg` | e1b3072ee | "self-made sound by Wansti" |
| `sounds/hurt.wav` | the same | 53d4f6cf1 | "self-made by MatzeB" |
| `sounds/brick.wav` | the same | 35e29f05f | "a self-made sound submitted by Yaniel, GPLv2+CC-by-sa" |
| `sounds/upgrade.wav`, `bump-upgrade.wav` | `upgrade.wav` | 673360ced | "Yaniel's sound"; the commit names Some_Person |
| `sounds/kick.wav`, `squish.wav`, `stomp.wav` | the same | 673360ced | "a self-made sound by Some_Person" |
| `sounds/ricochet.wav` | `iceblock_bump.wav` | 673360ced | "a self-made sound by Some_Person" |
| `sounds/explode.wav` | `explosion.wav` | 6a8c8ba37 | "a self-made sound (GPLv2+/CC-by-SA) by sommer" |
| `sounds/coffee.wav` | `fire-flower.wav` | 6afe39823 | "submitted as GPL by Bastian Zapf" |
| `sounds/fall.wav`, `shoot.wav` | the same | 6afe39823 | "added sounds from Nathan McCoy", no terms named |
| `music/SALCON.MOD` | `salcon.ogg` | 97cd425c0 | a remix by DJ Gentoo, "for which we have permission to release under GPL and CC-by-sa" |

`excellent.wav` and `herring.wav` are the Ogg files as WAV with one channel.
`SALCON.MOD` is Ogg Vorbis: the name is the one in the levels.

What stays from the release: `lifeup.wav` ("added sounds from Nathan McCoy", no
terms named), `warp.wav` ("submitted as GPL by Ricardo Cruz"), the music by
Marek Moeckel ("licensed under GPLv2+CC-by-sa") and `Mortimers_chipdisko.mod`
by Lukas Nystrand as Mortimer Twang ("explicit permission granted to release"
under the GPL and CC-by-sa).

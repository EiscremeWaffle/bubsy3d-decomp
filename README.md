<p align="center">
  <img src="docs\assets\Bubsy3Decomp_banner.svg" alt="Bubsy 3D: Furbitten Planet Decompilation" width="880" >
</p>

# <p align="center">Bubsy 3D: Furbitten Planet (USA)</p>




<p align="center"> 
<img src="https://decomp.dev/EiscremeWaffle/bubsy3d-decomp.svg?w=512&h=256" width="512" height="256">
</p>

[![Compiled similarity]][progress]
[![matched]][progress]

[Compiled similarity]: https://decomp.dev/EiscremeWaffle/bubsy3d-decomp.svg?mode=shield&measure=fuzzy_match_percent&label=Compiled+Similarity

[progress]: https://decomp.dev/EiscremeWaffle/bubsy3d-decomp

[matched]: https://decomp.dev/EiscremeWaffle/bubsy3d-decomp.svg?mode=shield&label=Matched+Functions&measure=matched_functions

A decompilation project of Bubsy 3D USA executable `SLUS_001.10`. 
This is a W.I.P., not nearly a complete source rebuild or whole-game decomp. 
The first badge shows objdiff's compiled-code similarity across the [mapped code](docs/code-map.md);
the second counts only exact functions. Neither measures gameplay accuracy. See the
[grounded movement draft](docs/player-bubsy.md#grounded-movement-draft) for behavioral evidence.

| Region | Serial | Executable | SHA-1 |
|---|---|---|---|
| USA | SLUS-00110 | `SLUS_001.10` | `4eb2cc4cf6d84470bb97217108ac713302978b53` |
## Why do this..?

Mostly just to figure out what makes the game such a mess under the hood 
I'm not planning on any kinda port or 'fix' of the game is just wanna take it apart out of my own curiosity!

## Contributing

Wanna help? Start with the [contribution guide](CONTRIBUTING.md). It
covers setup, choosing a bounded task, evidence standards, testing, and how
exact byte matches are counted.

## Documentation

- [Local setup and project status](docs/readme2.md)
- [Executable code map and discovery limits](docs/code-map.md)
- [Bubsy/player evidence and open questions](docs/player-bubsy.md)
- [Disc inventory](docs/disc-map.md)
- [Detailed decompilation and byte-matching workflow](docs/contributor-decompilation-guide.md)
- [GitHub and decomp.dev publication](docs/decomp-dev.md)


# LLM Usage
Due to how LLMs currently used to screw over Indie developers and make vibe coded ports of retro games...
I feel i gotta say that even tho I do use AI for alot of the decompiling process I dont let it vibe code this and just make guesses
Everything will end up being a exact byte for byte matche of the original source code in C 
accuracy is the highest priority

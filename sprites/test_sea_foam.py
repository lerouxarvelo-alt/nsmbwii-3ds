"""Check the player's extracted t317 data without distributing it."""

from hashlib import sha256
try:
    from . import sea_foam_assets as assets
except ImportError:
    import sea_foam_assets as assets


def test_original():
    source = (assets.OBJECT / "env_underwater.arc").read_bytes()
    assert sha256(source).hexdigest() == assets.SOURCE
    blob = assets.wii.load_wii(source)["g3d/env_underwater.brres"]
    light, shade, image = assets.ia8(blob)
    assert light == (255,255,255)
    assert shade == (108,150,166)
    assert len(image) == 64*64*2
    assert sha256(image).hexdigest() == "1b88df0886abc251afbeeab345096ab19b9d18afa7f00ef4e9e5d384e56513c5"
    # Decode each Morton address and compare the exact alpha and intensity
    # against the corresponding Wii 4x4 microtile. Include all edge pixels.
    for index in range(64*64):
        x = ((index//64)%8)*8 + (index&1) + (index>>1&2) + (index>>2&4)
        y = (index//512)*8 + (index>>1&1) + (index>>2&2) + (index>>3&4)
        texel = 0xe40 + (16*(y//4)+x//4)*32 + (4*(y%4)+x%4)*2
        assert image[2*index:2*index+2] == blob[texel:texel+2]
    assert set(assets.sites()) == {(0x104,a,z) for a in (0,1) for z in (0,1)}


if __name__ == "__main__":
    test_original()

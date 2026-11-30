# 골목 질주 스프라이트 제작

4×4 작업 시트 PNG를 생성해 앱 디렉터리에서 `python pack_atlas.py sheet.png res/assets.png`로 배치합니다.

```text
Flat 1-bit sprite sheet, transparent 4x4 grid. One ink, no shading. Row 1: right-facing cat idle, blink, run A, run B. Row 2: startled, crouch A, crouch B, cloud. Row 3: paper airplane A, airplane B, low box 1, low box 2. Row 4: low box 3, tall box 1, tall box 2, tall box 3. Numbers indicate the box count. Leave wide transparent gaps.
```

<details>
<summary>게임에 포함된 시트의 ImageGen 프롬프트</summary>

```text
Create a flat 1-bit sprite sheet for an original game called Alley Dash. One black ink color plus true transparency only. The style is plain early pixel game placeholders: tiny blocky silhouettes, no shading, no lighting, no colored or gray pixels, no highlights, no textures, no outline separate from the fill. Use only horizontal, vertical, and one-square staircase edges, very few shapes. A square 4 by 4 grid with exactly one centered sprite per cell, big transparent gutters and invisible grid lines. Row 1: a simple short right-facing cat idle, the same cat blinking, cat run legs apart, cat run legs tucked. The cat has a blocky body, pointy ears, a bent upright tail, and at most one transparent square eye; ordinary cat, no accessories. Row 2: cat startled, cat crouched low A, cat crouched low B, plain blocky cloud. Row 3: simple flat paper plane pointing left A, paper plane pointing left B, one low rectangular cardboard parcel, two low rectangular parcels. Row 4: three low rectangular parcels, one tall rectangular parcel, two tall rectangular parcels, three tall rectangular parcels. Parcels are front-facing filled rectangles with a simple tape notch at most, no perspective. Transparent background, no ground, no text, no decoration. Keep all 16 cell contents isolated.
```

</details>

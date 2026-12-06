# BEAT LAB 2 · Build a track

A proposed follow-up to BEAT LAB for anyone who has made a few loops on the FM-1. From the first chapter, the reader builds one song of their own. They choose the tempo and style, add to the same song in each chapter, and finish with a complete track they can play from start to finish.

**Firmware:** SLOOP 2.8.5, the same version as the original BEAT LAB.

**How it was made:** The outline and sample lesson were drafted with ChatGPT under the direction of @youngfirestarter. This proposal is submitted for the maintainer's feedback.

## What goes in the book

| Part | Try it on the FM-1 | Take it into your song |
| --- | --- | --- |
| 1 · Make a groove | Move the snare with the tempo and other drums fixed. Then change one thing of your own. | Pick a rhythm to keep. |
| 2 · Add a bassline | Use the same two notes, first with the kick and then in its gaps. Listen to both versions. | Keep the version that suits your beat. |
| 3 · Write a hook | Make a short idea with three notes. Repeat it, then change the last note. | Give the listener something to remember. |
| 4 · Turn a loop into a song | Save sections from one loop. Take out a sound in one section and bring it back in the next. | Make a beginning, a middle and an ending. |
| 5 · Play it through | Balance the tracks, set the order and listen once from start to finish. | Finish a short song and play it for someone. |

The examples can use a beat from the first book or one the reader makes up. House, dubstep and drum & bass can appear as recipe cards. The exercises work with any drum kit, sound or key that fits the reader's song.

## Sample lesson

The sample has a part opener and two practice pages. Numbered panel dots show what to touch, the printed grids show what should be lit, and a tick-box mission gives the reader room to try their own idea. It uses the same renderer, art and labels as the first book. The steps follow BEAT LAB's SLOOP 2.8.5 reference and still need a walk-through on a physical FM-1.

## Preview

Install the normal BEAT LAB dependencies and fetch the screen images as described in the project README. From the repository root, run:

```sh
preview_dir=$(mktemp -d)
cp -R beatlab theme assets "$preview_dir/"
mkdir -p "$preview_dir/content/en"
sed -e "s/^book_title: .*/book_title: BEAT LAB 2/" \
    -e "s/PART 1 · MEET YOUR FM-1/PART 1 · MAKE A GROOVE/" \
    content/en/strings.yaml > "$preview_dir/content/en/strings.yaml"
cp proposals/volume-2/01-groove.yaml "$preview_dir/content/en/"
(cd "$preview_dir" && python -m beatlab en)
printf '%s\n' "$preview_dir/dist/beatlab-en.pdf"
```

This builds the proposal in a temporary directory, outside the book's release workflow. The sample text uses the project's [CC BY-SA 4.0 content licence](../../LICENSE-content.md).

## Suggested pull request

**Title:** Propose a BEAT LAB follow-up with a sample groove lesson

**Description**

Thanks for making BEAT LAB. I'd like to propose **BEAT LAB 2 · Build a track**. From the first chapter, the reader builds one song of their own. They choose the tempo and style, add to the same song in each chapter, and finish with a complete track they can play from start to finish.

They can make a new beat or start with one from the first book, then choose the kit and sounds that fit their song. The outline and sample lesson were drafted with ChatGPT under the direction of @youngfirestarter. The proposed book targets **SLOOP 2.8.5**, just like the original.

1. **Make a groove.** Program a three-sound drum pattern, move the snare at a fixed tempo, and hear how its placement creates a half-time feel. Choose a variation to keep.
2. **Add a bassline.** Write a two-note bass pattern and compare notes that land with the kick with notes that land in the gaps. Choose the version that suits the beat.
3. **Write a hook.** Make a three-note melody, repeat it, and change its ending to make a variation the listener still recognises.
4. **Turn a loop into a song.** Save variations as sections. Create a beginning, middle and ending by taking sounds away, bringing them back and changing one transition.
5. **Play it through.** Balance the tracks, arrange the sections and play the song from start to finish. Listen back and make one final change.

This PR includes the five-chapter outline and a three-page sample of chapter one. The sample uses the existing YAML renderer, numbered FM-1 diagrams, beat grids and a tick-box mission. I checked the rendered PDF. The steps still need a walk-through on a physical FM-1 running SLOOP 2.8.5.

I'd love your feedback on whether the direction and the sample feel at home alongside the original.

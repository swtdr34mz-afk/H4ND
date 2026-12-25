# How H4ND tracks a hand, and how that was measured

Google's MediaPipe hand landmarker finds 21 points of a hand in a picture. What H4ND does before and after it decides how
well it plays:

1. `web/js/view.js`: the square. The tracker does not get the camera's picture but a square cut out of it that goes along
   with the hand (its speed counted in), a dark one made brighter and a little softer. No hand: the whole picture and its
   thirds in turn, first where the hand was lost.
2. `web/js/features.js`: what the hand shows. `sure()` says how sure each finger is out, from the points in the picture
   and in 3D, with weights learned from labelled photos. `HandTracks` follows the hands from picture to picture.
3. `web/js/mapper.js`, `core/Mapper.h`, `core/FxEngine.h`: an even line from one picture to the next, then SMOOTH.

## Fingers, 6070 photos of real hands counted by people

| | before (2.1) | now |
|---|---|---|
| webcams, in rooms and outdoors (HandsDataset) | 96.9 % | 98.7 % |
| turned, from the back, small (finger counting images) | 87.8 % | 94.4 % |
| 218 students (Sign Language Digits) | 97.3 % | 97.9 % |
| other signs, dark against the light (HG10) | 84.4 % | 93.9 % |

These are the photos the weights were learned from. Learned without the collection that is tested, the numbers are 98.4,
93.4, 97.7 and 91.4 %.

## The square, films made from photos (18 hands, 1280 x 720, moved, blurred, darkened, noise added)

Hand lost / fingers right:

| | before (2.1) | now |
|---|---|---|
| still | 0 % / 99.7 % | 0 % / 100 % |
| three palms in 0.2 s, 30 pictures a second | 4.1 % / 95.7 % | 0.4 % / 98.1 % |
| three palms in 0.3 s, blurred | 7.9 % / 89.2 % | 4.0 % / 93.2 % |
| dark and noisy | 83.3 % / 16.7 % | 0.3 % / 98.8 % |
| dark, moving | 60.5 % / 39.0 % | 4.4 % / 95.2 % |
| far away | 44.9 % / 51.6 % | 10.2 % / 79.4 % |

One hand rests at the bottom of the picture, a second or two later another is raised and moves (14 pairs): before, the
resting one was kept every time; now the raised one plays in 12 of 14, after about half a second.

The points of a still hand tremble by 0.25 % of a palm (0.33 % before).

## TURN and PINCH

- PINCH is the way between the tips of thumb and index finger, in palms, half from the picture and half from the 3D points.
  In 331 pinched hands of the photos it is seen in 99 % (the middle one: fully closed), an open hand shows more than a
  fifth of a pinch in 1 % or less, a fist never: two of the other three fingers have to be out.
- A pinched hand that closes to a fist (FREEZE) keeps the pinch it had 130 ms before.
- TURN is the lean of the line from the wrist to the knuckles, 39 degrees to each side. People hold a hand up 15 to 20
  degrees off the vertical, each their own way: SET UP takes that as the middle.

## Two things learned

- Nothing in the tracking may ask the graphics chip for pixels (`getImageData`), and the square has one size: each is a
  wait for all that the show draws. The brightness is read from the camera picture's own memory.
- Brighter is not always better: the search tries a dark picture brighter, as it is and half way, and stays with what
  found the hand. `tests/modes.py` runs one and two hands, on the thread and on the page, light and dark.

## The sound

At 30 pictures a second and an even move the volume's speed used to go up and down five to one between two pictures; now
it stays within 4 %. The delay is the same (38 ms at 30 pictures a second, 41 before).

## The photos

[HandsDataset](https://github.com/SubhiH/HandsDataset) and
[Sign-Language-Digits-Dataset](https://github.com/ardamavi/Sign-Language-Digits-Dataset) (both Apache 2.0),
[HG10](https://github.com/Matt-F-Wu/HG10) and the
[finger counting images](https://github.com/EPSRC-NUMBERS/Human-Robot_Finger-Counting_Dataset). `test/many-hands.json` holds the
points of 240 hands of the first two, no pictures.

What this cannot say: how it does with a given camera in a given room, and there is no real film of a quick hand in it.

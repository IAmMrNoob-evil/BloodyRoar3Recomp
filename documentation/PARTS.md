# The parts of Bloody Roar 3

The game has 2391 functions. The makers' own code was split over about 108 source files; together with the libraries they form the 30 parts below.
"Likely" means that I have not read enough of that part to be sure what it is. The borders were worked out from the data of the files, so a function next to a border can belong to its neighbour.

## What the player sees

| No. | Part | Functions | Explained | Size | What it does | Where |
|---|---|---|---|---|---|---|
| 1 | Menus and screens | 82 | 82 | 67 KB | character and stage select, the VS screen, controller settings, results, ranking, name entry, "has been unlocked" messages, loading screens, company logos, the life bars and beast gauges, and the text and pictures all menus are made of | `146AE8-1475BC`, `1A93C0-1A97A0`, `1AB138-1BADA8` |
| 2 | Practice mode | 13 | 13 | 8 KB | the practice menu and what the training opponent does | `147B90-149238` |
| 3 | Main program and game modes | 89 | 89 | 26 KB | which screen comes next (title, demo, select, arcade, fight, ending), the options, and the order of the opponents | `12A1F8-12CCFC`, `16A258-16DA0C`, `1BADE0-1BB310` |
| 4 | Rankings and play data | 27 | 27 | 7 KB | play time, wins, how often each character was used, the ranking tables | `12CD88-12E884` |
| 5 | Memory card | 45 | 45 | 13 KB | saving and loading, and the messages about the memory card | `1C5370-1C8698` |
| 6 | Makers' hidden menus and viewers | 56 | 56 | 35 KB | start menu, debug pause, display, light, camera, sound, movie and file menus, and the viewers for models, motions and textures | `1BB358-1C39D4` |
| 7 | Makers' test programs | 62 | 62 | 40 KB | the test programs of two of the makers (SHIBA and SAHO) and their editor for moves | `165E40-169B58`, `1801B4-1843B8`, `18E700-18FD44` |

## The fight

| No. | Part | Functions | Explained | Size | What it does | Where |
|---|---|---|---|---|---|---|
| 8 | Rounds and matches | 37 | 37 | 10 KB | joining with START, start and end of a round, who won, continue | `12E8A8-130FC0` |
| 9 | Fighters and their moves | 89 | 89 | 30 KB | making a fighter, choosing and playing moves, walking, jumping, turning | `1310D8-13875C`, `1398B0-139A10` |
| 10 | Hits, damage, life and beast gauge | 41 | 41 | 21 KB | what hits what, combos, damage, guarding, life and the beast gauge | `138928-139438`, `139A78-13DE0C` |
| 11 | Button commands | 26 | 26 | 5 KB | turning the buttons into commands and special attacks | `13DE80-13F0C4` |
| 12 | Computer opponent | 26 | 26 | 29 KB | what the computer does, partly from recorded button presses | `160098-165B48`, `17C46C-17D770` |
| 13 | Replay | 25 | 25 | 7 KB | recording and showing a replay | `13F0F8-140B74` |
| 14 | Camera | 27 | 27 | 15 KB | the fight camera and the camera moves | `140BB8-142C78`, `170DC0-172110` |
| 15 | Stages | 27 | 27 | 14 KB | floors and the walls, which have life and can break | `143260-146998` |
| 16 | Hit effects, trails and particles | 62 | 62 | 114 KB | light trails behind arms and legs, particles, and the many effects of hits and special moves | `147678-147B80`, `1747C8-175DF0`, `18FEA0-1A8C3C`, `1A9978-1AAEA8` |

## The engine

| No. | Part | Functions | Explained | Size | What it does | Where |
|---|---|---|---|---|---|---|
| 17 | Script language | 65 | 65 | 89 KB | the makers' own small language: 45 groups of commands that run the characters, stages and menus | `149BD8-15FE84` |
| 18 | Tasks and memory | 82 | 82 | 10 KB | the list of everything that runs, and handing out memory | `122E30-125A40` |
| 19 | Files and disc | 57 | 57 | 9 KB | finding and loading files from the disc | `119B48-11BE2C` |
| 20 | Controllers | 7 | 7 | 3 KB | reading the two controllers | `11EA78-11F4AC` |
| 21 | Drawing | 348 | 348 | 120 KB | sending models, textures, letters and flat shapes to the graphics chip, and showing the picture | `100008-10F9D8`, `110B68-119B38`, `11BFE8-11EA38`, `17A040-17A930`, `17DD28-17FB84` |
| 22 | Models and objects | 73 | 73 | 21 KB | loading models, joining their pieces, the list of all models | `16DAF8-170C80`, `172260-17446C` |
| 23 | Motions | 50 | 50 | 15 KB | playing the animations | `1763C8-179FC4` |
| 24 | Cloth and hair | 35 | 35 | 40 KB | parts that swing on their own (the makers call it "Hira", probably from the Japanese word for fluttering) | `184630-18E630` |
| 25 | Collision shapes | 33 | 33 | 18 KB | balls, boxes, planes and lines that are tested against each other | `125B68-12A1D8` |
| 26 | Vectors and angles | 91 | 91 | 13 KB | small calculations that everything else uses, and a speed meter | `120950-122D20`, `17AC78-17C034`, `17D938-17DCF4` |
| 27 | Text for the makers | 37 | 37 | 9 KB | printing on the screen and to the makers' computer, and error messages | `10FC88-11085C`, `11F550-120698` |
| 28 | Sound | 57 | 57 | 10 KB | sound effects, music, volumes | `1C3EC0-1C5368`, `1C8938-1C9BB0` |
| 29 | Movies | 122 | 122 | 18 KB | playing the videos | `1C9BCC-1CE300` |

## Not made for this game

| No. | Part | Functions | Explained | Size | What it does | Where |
|---|---|---|---|---|---|---|
| 30 | Sony's libraries and the C library | 600 | 0 | 132 KB | the console's own functions, video decoding, memory card, disc, controllers, calculations, texts. Left out on purpose, because it is not the game's own code | `1CE410-1F17F0` |

// Story levels of the first game, to walk around in: world, textures, collision and coins come from the player's own copy, characters, camera and
// display from this game's Waterhole, which it stands in for (source/runtime/native_mad1level.h, MAD2_MAD1LEVEL). The same thing for developers,
// with more explanation: tools/mad1/level.py. A level of the first game is made of areas far from each other; a gate near the start of each leads
// to the next one.

package main

import (
	"bytes"
	"encoding/hex"
	"regexp"
	"slices"
	"strings"
)

const (
	storyVersion = 14 // raise it when the result changes: it is made again
	storyBase    = "Content/Streams/win/Waterhole.bld"
	storyLeast   = 150 // triangles; smaller areas are leftovers of cutscenes
)

// levels whose result changed since the others' did: only these are made again (the numbers stay when storyVersion is raised)
var storyNewer = map[string]int{"shuffle": 2}

type storyLevel struct {
	key, name, stream string
	start, who        string // the object of the first game where the level begins, the character
	from, n           int    // first area and number of areas (0 = all) of a level too big for one file
}

var storyLevels = []storyLevel{ // in the first game's order
	{"kingofny", "King of New York", "kingofny", "Marty Actor", "Marty", 0, 0},
	{"escape", "Marty's Escape", "escape", "checkpoint_x_martys_pen", "Marty", 0, 0},
	{"street", "N.Y. Street Chase", "street", "Alex Actor", "Alex", 0, 0},
	{"mutiny", "Penguin Mutiny", "mutiny", "", "Marty", 0, 0},
	{"jungle", "Mysterious Jungle", "jungle", "Alex Actor", "Alex", 0, 0},
	{"lemurs", "Save the Lemurs", "lemurs", "Marty Actor", "Marty", 0, 0},
	{"banquet", "Jungle Banquet", "banquet", "Gloria Actor", "Gloria", 0, 0},
	{"coming2", "Coming of Age 1", "coming", "Melman Actor", "Melman", 2, 9}, // the hub, where it begins
	{"coming", "Coming of Age 2", "coming", "Marty Actor", "Marty", 0, 2},
	{"beach", "Back to the Beach", "beach", "Alex Actor", "Alex", 0, 0},
	{"rescue", "Marty to the Rescue", "rescue", "Alex Actor", "Alex", 0, 0},
	{"battle", "Final Battle", "battle", "Alex Actor", "Alex", 0, 0},
	{"kingofnyplay", "King of New York (story)", "kingofny", "Marty Actor", "Marty", 0, 0},
	{"escapeplay", "Marty's Escape (story)", "escape", "checkpoint_x_martys_pen", "Marty", 0, 0},
	{"streetplay", "N.Y. Street Chase (story)", "street", "Alex Actor", "Alex", 0, 0},
	{"mutinyplay", "Penguin Mutiny (story)", "mutiny", "", "Marty", 0, 0},
	{"jungleplay", "Mysterious Jungle (story)", "jungle", "Alex Actor", "Alex", 0, 0},
	{"lemursplay", "Save the Lemurs (story)", "lemurs", "Marty Actor", "Marty", 0, 0},
	{"banquetplay", "Jungle Banquet (story)", "banquet", "Gloria Actor", "Gloria", 0, 0},
	{"comingplay", "Coming of Age (story)", "coming", "Melman Actor", "Melman", 0, 0},
	{"beachplay", "Back to the Beach (story)", "beach", "Alex Actor", "Alex", 0, 0},
	{"rescueplay", "Marty to the Rescue (story)", "rescue", "Alex Actor", "Alex", 0, 0},
	{"battleplay", "Final Battle (story)", "battle", "Alex Actor", "Alex", 0, 0},
	{"rave", "Lemur Rave", "rave", "", "Marty", 0, 0},
	{"shuffle", "Shuffleboard", "shuffle", "", "Marty", 0, 0},
}

// mini: not a story level, it has an entry in the minigame menu.
func (l storyLevel) mini() bool { return l.key == "rave" || l.key == "shuffle" }

// play: the first game's own scripts run in it (native_mad1play.h) and draw their things themselves: no yellow gates, totems, coins or props of ours.
func (l storyLevel) play() bool { return strings.HasSuffix(l.key, "play") }

// of: the level itself or the way it is played
func (l storyLevel) of(key string) bool { return strings.TrimSuffix(l.key, "play") == key }

func storyOf(key string) *storyLevel {
	for i := range storyLevels {
		if storyLevels[i].key == key {
			return &storyLevels[i]
		}
	}
	return nil
}

// storyKind says what a material of Waterhole can be used for.
func storyKind(n string) string {
	for _, k := range [][2]string{{"ZebraTree_Bark", "solid"}, {"ZebrTree_Branches", "solid"}, {"ZebraTree_Leaves", "alpha"}, {"Base_DryGrass_", "blend"}, {"Base_HippoGrass", "blend"},
		{"Base_LionWall", "blend"}, {"Base_LionGrass", "blend"}, {"Base_BurmToGrass", "blend"}, {"Base_liongrass", "blend"}} {
		if strings.HasPrefix(n, k[0]) {
			return k[1]
		}
	}
	return ""
}

// pictures of Waterhole nobody sees any more: its land and the figures that are not in storyKeep; never those of the players, their clothes and portraits
var storyFree = regexp.MustCompile(`/Levels/|/Models/(Crocodile|CrocBoss|Elephant|Giraffe|Granny|Granny_Purse|Lion|MotoMoto|Jeep|Desk|Boulder|dutyfree|crane|rhino|Throne_Julian|Toad|Ostrich_Egg|BeeHive|Bee)/`)

var storyFlat = &rgba{16, 16, bytes.Repeat([]byte{0, 128, 0, 128}, 256)} // flat normal map: x in alpha, y in green
var storyLook = gLook{[]string{"Opaque", "NoShadow", "Trans", "YonIgnore", "Props", "Inst", "Gates"}, 5000 * 3, 0, 1, 0,
	map[int]gTex{1: {"n1", storyFlat}, 2: {"black", solid(0, 0, 0)}, 9: {"n9", storyFlat}, 10: {"black10", solid(0, 0, 0)}},
	map[int]gTex{4: {"n4", storyFlat}, 5: {"black5", solid(0, 0, 0)}, 6: {"lit6", solid(255, 255, 255)}, 11: {"n11", storyFlat}, 12: {"black12", solid(0, 0, 0)}}, true} // 6 = baked light

// actors of Waterhole that stay: the players and what belongs to them
var storyKeep = strings.Split("Alex|Gloria|Marty|Melman|Player Switcher|Player UI Controller|Camera Controller|Camera Shaker|Button_Icon_Manager|Clock Tick SFX Controller|Health Controller|Edge Climber|Attention Getter|"+
	"_SaveInfoManager|A Start of the Level|Mango_Thrown|Alex_MangoPickup|Melman_CopterBlur2|Gloria_BubbleShotProjectile|Gloria_AirBubble|Enemy Death Effects|Cam_SideToSide|Respawn_marker|Alex_RoarCone|"+
	"GenericTarget|Generic_MeasurementActor|scratch position actor|Home|DF_MelmanTarget", "|")
var storyKeepStart = regexp.MustCompile(`^(Clothing_|hurt |Hurt 0|viewportSettings_|Alex_Anims|Melman_Anims|Gloria_Anims|Marty_Anims|Button_)`)

// models of the first game that just stand there; what moves, talks or is picked up is not in here
var storyProps = strings.Split("HayBale|garbage_can|janitor_cart|fort|fort_wall|Kick_gate|PressurePlate|jumpRing|Horizontal_jumpRing|powerstone_stage_new|bucket|zoovenir_alex_glove|zoovenir_alex_crown|"+
	"zoovenir_gloria_flowers|zoovenir_marty_strawhat|zoovenir_marty_glasses|zoovenir_gloria_starfish|zoovenir_melman_clock|zoovenir_melman_tissuebox|rubba_ducky|stuffed_bear", "|")

// ---- the first game ----

type m1Actor struct {
	set         []byte // block 1: the settings of its script
	name, model string
	m           [16]float64
	clips       map[int]string // the model's animations
}

func (o m1Actor) at() vec3 { return vec3{o.m[12], o.m[13], o.m[14]} }

var m1GUID = regexp.MustCompile(`\{([0-9A-Fa-f]{8})-([0-9A-Fa-f]{4})-([0-9A-Fa-f]{4})-([0-9A-Fa-f]{4})-([0-9A-Fa-f]{12})\}`)

// m1Placed: the actors of a level with the model they show ("" = none).
func m1Placed(d []byte) (out []m1Actor) {
	guid := func(v []byte) string { // as it is stored: the first three numbers turned around
		m := m1GUID.FindSubmatch(v)
		if m == nil {
			return ""
		}
		var r []byte
		for i, x := range m[1:] {
			b, _ := hex.DecodeString(string(x))
			if i < 3 {
				slices.Reverse(b)
			}
			r = append(r, b...)
		}
		return string(r)
	}
	file, model, clips := map[string]string{}, map[string][]string{}, map[string]map[int]string{}
	type prop struct {
		class string
		key   int
	}
	type raw struct {
		a     m1Actor
		model []byte
	}
	var acts []raw
	for o := 0; o+12 <= len(d); {
		t, n := gu32(d, o), gu32(d, o+4)
		if o+12+n > len(d) {
			break
		}
		b := d[o+12 : o+12+n]
		o += 12 + n
		if t == 0x716 && len(b) > 8 {
			if k := gu32(b, 4); k < 200 && 28+k <= len(b) {
				at := 8 + k
				if gu32(b, at) == 16 {
					at += 4
				}
				file[string(b[at:at+16])] = cString(b[8 : 8+k])
			}
		}
		if t != 0x704 {
			continue
		}
		props := map[prop][]byte{}
		var c, class, id string
		var x raw
		has, moves := false, map[int]string{}
		var refs []string // the files it names: model and animations in any order
		for i := 4; i+8 <= len(b); {
			z, k := gu32(b, i), gu32(b, i+4)
			if z < 8 || i+z > len(b) {
				break
			}
			v := b[i+8 : i+z]
			i += z
			switch {
			case k == 0x20000000:
				class = cString(v)
			case k == 0x40000000:
				id = string(v)
			case k == 0x80000000:
				c = cString(v)
			case c == "CSystemCommands" && len(v) == 64:
				has = true
				for j := range x.a.m {
					x.a.m[j] = gf32(v, 4*j)
				}
			case c == "CTFBModel" && k == 3 && len(v) > 44:
				moves[gu32(v, 0)] = guid(v[4:])
			default:
				if c == "CSystemCommands" && k == 0 && len(v) >= 16 {
					refs = append(refs, string(v[:16]))
				}
				if _, ok := props[prop{c, k}]; !ok {
					props[prop{c, k}] = v
				}
			}
		}
		if class == "CTFBModel" {
			model[id], clips[id] = refs, moves
		} else if class == "CProtoActor" && has {
			x.a.name, x.a.set, x.model = cString(props[prop{"CProtoActor", 0}]), props[prop{"CProtoActor", 1}], props[prop{"CProtoActor", 2}]
			acts = append(acts, x)
		}
	}
	for _, x := range acts {
		id := guid(x.model)
		x.a.clips = map[int]string{}
		for _, g := range model[id] {
			if x.a.model == "" || !strings.HasSuffix(strings.ToLower(x.a.model), ".dff") && strings.HasSuffix(strings.ToLower(file[g]), ".dff") {
				x.a.model = file[g]
			}
		}
		for k, g := range clips[id] {
			x.a.clips[k] = file[g]
		}
		out = append(out, x.a)
	}
	return
}

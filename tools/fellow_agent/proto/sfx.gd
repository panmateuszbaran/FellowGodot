extends RefCounted
## The prototyping kit's sounds, made from code (milestone 347): a game from code has no sound files, so its effects are
## synthesized as an 8-bit game's were — an oscillator (square, saw, triangle, sine or noise) sliding in pitch, notes in
## turn, vibrato, a low-pass filter, an envelope — into an AudioStreamWAV, once per preset (cached).
##
##     var coin := P.sound(self, "coin")     # an AudioStreamPlayer (proto.gd), then coin.play()
##     var s := Sfx.make("explosion")        # the stream itself
##     var s2 := Sfx.make({"wave": "saw", "freq": 660.0, "slide": -2.0, "decay": 0.3})   # one of the game's own
##
## Presets: coin, jump, hit, explosion, blip, powerup, laser, alarm, step, win, lose. A spec's keys (all optional):
##   wave "square" | "saw" | "triangle" | "sine" | "noise";  freq Hz;  duty (square) 0-1;  slide octaves a second;
##   notes [semitones...] played in turn, note s each;  vibrato depth (a fraction of the pitch) at vibrato_rate Hz;
##   attack, sustain, decay s (the length is their sum);  punch: extra loudness at the sustain's start, fading;
##   lowpass Hz (none: 0) sliding by lowpass_slide octaves a second;  volume 0-1 (the peak).

const RATE := 22050

const PRESETS := {
	"coin": {"wave": "square", "freq": 987.8, "notes": [0, 7], "note": 0.07, "sustain": 0.08, "decay": 0.25},
	"jump": {"wave": "square", "duty": 0.25, "freq": 300.0, "slide": 1.6, "sustain": 0.06, "decay": 0.18},
	"hit": {"wave": "noise", "freq": 1200.0, "slide": -2.5, "sustain": 0.04, "decay": 0.2, "punch": 0.5, "lowpass": 3500.0},
	"explosion": {"wave": "noise", "freq": 420.0, "slide": -1.0, "attack": 0.005, "sustain": 0.12, "decay": 0.6, "punch": 0.6, "lowpass": 2500.0, "lowpass_slide": -2.0},
	"blip": {"wave": "square", "freq": 1318.5, "sustain": 0.04, "decay": 0.05, "volume": 0.5},
	"powerup": {"wave": "square", "freq": 440.0, "slide": 1.0, "vibrato": 0.06, "vibrato_rate": 12.0, "sustain": 0.2, "decay": 0.3},
	"laser": {"wave": "saw", "freq": 1400.0, "slide": -3.0, "sustain": 0.05, "decay": 0.18, "lowpass": 6000.0},
	"alarm": {"wave": "square", "freq": 740.0, "notes": [0, 4, 0, 4], "note": 0.09, "sustain": 0.36, "decay": 0.05, "volume": 0.55},
	"step": {"wave": "noise", "freq": 2200.0, "sustain": 0.01, "decay": 0.06, "lowpass": 1400.0, "volume": 0.4},
	"win": {"wave": "square", "freq": 523.25, "notes": [0, 4, 7, 12], "note": 0.11, "sustain": 0.44, "decay": 0.35, "vibrato": 0.01, "vibrato_rate": 6.0},
	"lose": {"wave": "triangle", "freq": 392.0, "notes": [0, -3, -7, -12], "note": 0.16, "sustain": 0.64, "decay": 0.4, "volume": 0.8},
}

static var _cache := {}


## The stream of a preset's name or a spec (a Dictionary of the keys above). `seed` other than 0: a variation (the pitch
## within ±4 %, the noise's own values), for a sound played often.
static func make(sound: Variant, seed := 0) -> AudioStreamWAV:
	var key := str(sound) + "#" + str(seed)
	if _cache.has(key):
		return _cache[key]
	var pcm := samples(sound, seed)
	var data := PackedByteArray()
	data.resize(pcm.size() * 2)
	for i in pcm.size():
		data.encode_s16(i * 2, int(clampf(pcm[i], -1.0, 1.0) * 32767.0))
	var s := AudioStreamWAV.new()
	s.format = AudioStreamWAV.FORMAT_16_BITS
	s.mix_rate = RATE
	s.stereo = false
	s.data = data
	_cache[key] = s
	return s


## The samples (-1 to 1, RATE a second) of a preset or a spec.
static func samples(sound: Variant, seed := 0) -> PackedFloat32Array:
	var spec: Dictionary = PRESETS.get(sound, {}) if sound is String else sound
	if sound is String and not PRESETS.has(sound):
		push_error("proto: no sound preset \"%s\" (%s)" % [sound, ", ".join(PRESETS.keys())])
	var rng := RandomNumberGenerator.new()
	rng.seed = 7919 + seed
	var wave: String = spec.get("wave", "square")
	var freq: float = spec.get("freq", 440.0) * (rng.randf_range(0.96, 1.04) if seed != 0 else 1.0)
	var duty: float = spec.get("duty", 0.5)
	var slide: float = spec.get("slide", 0.0)
	var notes: Array = spec.get("notes", [0])
	var note: float = spec.get("note", 1e9)
	var vibrato: float = spec.get("vibrato", 0.0)
	var vibrato_rate: float = spec.get("vibrato_rate", 6.0)
	var attack: float = maxf(spec.get("attack", 0.0), 0.002) # no click at the start
	var sustain: float = spec.get("sustain", 0.1)
	var decay: float = maxf(spec.get("decay", 0.2), 0.005)
	var punch: float = spec.get("punch", 0.0)
	var lowpass: float = spec.get("lowpass", 0.0)
	var lowpass_slide: float = spec.get("lowpass_slide", 0.0)
	var volume: float = spec.get("volume", 0.7)
	var n := int((attack + sustain + decay) * RATE)
	var out := PackedFloat32Array()
	out.resize(n)
	var noise := PackedFloat32Array()
	noise.resize(32)
	for k in 32:
		noise[k] = rng.randf_range(-1.0, 1.0)
	var phase := 0.0
	var filtered := 0.0
	var dc_in := 0.0
	var dc_out := 0.0
	var peak := 0.0
	for i in n:
		var t := float(i) / RATE
		var semis: float = notes[mini(int(t / note), notes.size() - 1)]
		var f := freq * pow(2.0, slide * t + semis / 12.0) * (1.0 + vibrato * sin(TAU * vibrato_rate * t))
		f = clampf(f, 20.0, RATE * 0.45)
		var last := phase
		phase = fmod(phase + f / RATE, 1.0)
		var v := 0.0
		match wave:
			"square":
				v = 1.0 if phase < duty else -1.0
			"saw":
				v = 1.0 - 2.0 * phase
			"triangle":
				v = 4.0 * absf(phase - 0.5) - 1.0
			"sine":
				v = sin(TAU * phase)
			"noise":
				if phase < last: # a new period: new values (noise pitched by the frequency, as sfxr's)
					for k in 32:
						noise[k] = rng.randf_range(-1.0, 1.0)
				v = noise[int(phase * 32.0) % 32]
		if lowpass > 0.0:
			var cutoff := clampf(lowpass * pow(2.0, lowpass_slide * t), 20.0, RATE * 0.45)
			filtered += (1.0 - exp(-TAU * cutoff / RATE)) * (v - filtered)
			v = filtered
		var env := 1.0
		if t < attack:
			env = t / attack
		elif t < attack + sustain:
			env = 1.0 + punch * (1.0 - (t - attack) / sustain)
		else:
			env = maxf(0.0, 1.0 - (t - attack - sustain) / decay)
		v *= env
		# No DC (a square of uneven duty, a short noise's average): a thump in the speaker at each end otherwise.
		dc_out = v - dc_in + 0.995 * dc_out
		dc_in = v
		v = dc_out
		out[i] = v
		peak = maxf(peak, absf(v))
	if peak > 0.0:
		var fade := mini(int(0.004 * RATE), n) # the last 4 ms to silence (what the filters left)
		for i in n:
			out[i] *= volume / peak * minf(1.0, float(n - 1 - i) / fade)
	return out

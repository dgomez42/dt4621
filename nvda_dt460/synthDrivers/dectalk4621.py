# Future Modules:
from __future__ import annotations

# Built-in Modules:
from collections import OrderedDict
from ctypes import (
	byref,
	c_char,
	c_void_p,
	cast,
	cdll,
	create_string_buffer,
	POINTER,
	pointer,
	sizeof,
	string_at,
	Structure,
	windll,
)
from ctypes.wintypes import DWORD
from io import BytesIO
import logging
import os
from queue import SimpleQueue, Empty as QueueEmptyError
import threading

# NVDA Modules:
import config
from logHandler import log
from nvwave import WavePlayer
try: from nvwave import usingWasapiWavePlayer
except:
	def usingWasapiWavePlayer():
		return False
import speech
from speech.commands import IndexCommand, CharacterModeCommand, PitchCommand, SpeechCommand
import synthDriverHandler
from winUser import WNDCLASSEXW, WNDPROC
from autoSettingsUtils.driverSetting import NumericDriverSetting, BooleanDriverSetting


DECTALK_PATH = os.path.abspath(os.path.join(os.path.dirname(__file__), "dectalk4621", "dectalk.dll"))
OWN_AUDIO_DEVICE = 1
DO_NOT_USE_AUDIO_DEVICE = 0x80000000
FORMAT = 0x00000004  # 11025KHZ mono.
INDEX_ARRAY_SIZE = 1
SAMPLES = 2048


dectalk = cdll.LoadLibrary(DECTALK_PATH)


def errcheck(res, func, args):
	if res != 0:
		raise RuntimeError("%s: code %d" % (func.__name__, res))
	return res


dectalk.TextToSpeechStartup.errcheck = errcheck
dectalk.TextToSpeechSpeak.errcheck = errcheck
dectalk.TextToSpeechAddBuffer.errcheck = errcheck
dectalk.TextToSpeechOpenInMemory.errcheck = errcheck
dectalk.TextToSpeechGetCaps.errcheck = errcheck


def clear_queue(q):
	while not q.empty():
		try:
			q.get_nowait()
		except QueueEmptyError:
			continue


def _bgExec(q, func, *args, **kwargs):
	q.put((func, args, kwargs))


class BgThread(threading.Thread):
	def __init__(self, q):
		threading.Thread.__init__(self)
		self.setDaemon(True)
		self.finished = threading.Event()
		self.q = q

	def close(self):
		self.finished.set()

	def run(self):
		while not self.finished.is_set():
			try:
				func, args, kwargs = self.q.get()
				if func is None:
					self.close()
				else:
					func(*args, **kwargs)
			except Exception:
				logging.error("bgThread.run", exc_info=True)


class TTS_CAPS_T(Structure):
	_fields_ = [
		("dwNumberOfLanguages", DWORD),
		("lpLanguageParamsArray", c_void_p),  # Don't care.
		("dwSampleRate", DWORD),
		("dwMinimumSpeakingRate", DWORD),
		("dwMaximumSpeakingRate", DWORD),
		("dwNumberOfPredefinedSpeakers", DWORD),
		("dwCharacterSet", DWORD),
		("version", DWORD),
	]


class TTS_INDEX_T(Structure):
	_fields_ = [
		("dwIndexValue", DWORD),
		("dwIndexSampleNumber", DWORD),
		("dwReserved", DWORD),
	]


class TTS_BUFFER_T(Structure):
	_fields_ = [
		("lpData", POINTER(c_char * (SAMPLES * 2))),
		("lpPhonemeArray", c_void_p),
		("lpIndexArray", POINTER(INDEX_ARRAY_SIZE * TTS_INDEX_T)),
		("dwMaximumBufferLength", DWORD),
		("dwMaximumNumberOfPhonemeChanges", DWORD),
		("dwMaximumNumberOfIndexMarks", DWORD),
		("dwBufferLength", DWORD),
		("dwNumberOfPhonemeChanges", DWORD),
		("dwNumberOfIndexMarks", DWORD),
		("dwReserved", DWORD),
	]


class SynthDriver(synthDriverHandler.SynthDriver):
	name = "dectalk4621"
	description = "DECtalk 4.62.1 (4.60 engine)"
	language = None
	supportedSettings = (
		synthDriverHandler.SynthDriver.VoiceSetting(),
		synthDriverHandler.SynthDriver.RateSetting(),
		synthDriverHandler.SynthDriver.PitchSetting(),
		synthDriverHandler.SynthDriver.InflectionSetting(),
		synthDriverHandler.SynthDriver.VolumeSetting(),
		BooleanDriverSetting("pauses", "&Shorten pauses", True, defaultVal=True),
	)
	supportedCommands = {
		IndexCommand,
		CharacterModeCommand,
		PitchCommand,
	}
	supportedNotifications = {
		synthDriverHandler.synthIndexReached,
		synthDriverHandler.synthDoneSpeaking,
	}
	_voices = OrderedDict()
	# The user-guide voices of this DLL (average pitch AP and pitch range PR from PH/p_us_vdf_499.c).
	# Pitch and inflection at 50 leave each voice exactly as defined; other values scale from there.
	_voices["p"] = {"name": "Paul", "pitch": 122, "inflection": 100}
	_voices["b"] = {"name": "Betty", "pitch": 208, "inflection": 140}
	_voices["h"] = {"name": "Harry", "pitch": 89, "inflection": 80}
	_voices["f"] = {"name": "Frank", "pitch": 155, "inflection": 90}
	_voices["d"] = {"name": "Dennis", "pitch": 110, "inflection": 135}
	_voices["k"] = {"name": "Kit", "pitch": 306, "inflection": 210}
	_voices["u"] = {"name": "Ursula", "pitch": 240, "inflection": 135}
	_voices["r"] = {"name": "Rita", "pitch": 106, "inflection": 80}
	_voices["w"] = {"name": "Wendy", "pitch": 200, "inflection": 175}
	minRate = 75
	maxRate = 650
	_pauses=True
	wmIndex = 0
	wmBuffer = 0
	appInstance = windll.kernel32.GetModuleHandleW(None)
	nvdaDtSoftWndCls = WNDCLASSEXW()
	nvdaDtSoftWndCls.cbSize = sizeof(nvdaDtSoftWndCls)
	nvdaDtSoftWndCls.hInstance = appInstance
	nvdaDtSoftWndCls.lpszClassName = "nvdaDtSoftWndCls"

	@classmethod
	def check(cls):
		return True

	def __init__(self):
		self._voice = "p"
		self._pitchPct = 50
		self._inflectionPct = 50
		self.dt_rate = 180
		self.dt_volume = 1
		self.audioData = BytesIO()
		self.setup_wndproc()
		self._messageWindowClassAtom = windll.user32.RegisterClassExW(byref(self.nvdaDtSoftWndCls))
		self._messageWindow = windll.user32.CreateWindowExW(
			0,
			self._messageWindowClassAtom,
			"nvdaDtSoftWndCls window",
			0,
			0,
			0,
			0,
			0,
			None,
			None,
			self.appInstance,
			None,
		)
		self.handle = c_void_p()
		cwd = os.getcwd()
		os.chdir(os.path.dirname(DECTALK_PATH))
		dectalk.TextToSpeechStartup(self._messageWindow, byref(self.handle), -1, DO_NOT_USE_AUDIO_DEVICE)
		caps = TTS_CAPS_T()
		dectalk.TextToSpeechGetCaps(byref(caps))
		self.maxRate = caps.dwMaximumSpeakingRate
		self.minRate = caps.dwMinimumSpeakingRate
		self.dt_version = caps.version
		log.info("DECTalk Version %s.", self.dt_version)
		os.chdir(cwd)
		self.wmIndex = windll.user32.RegisterWindowMessageW("DECtalkIndexMessage")
		self.wmBuffer = windll.user32.RegisterWindowMessageW("DECtalkBufferMessage")
		self.mem_buffer = TTS_BUFFER_T()
		self.index_array = (TTS_INDEX_T * INDEX_ARRAY_SIZE)()
		buffer = create_string_buffer(SAMPLES * 2)
		self.mem_buffer.lpData = pointer(buffer)
		self.mem_buffer.lpIndexArray = pointer(self.index_array)
		self.mem_buffer.dwMaximumBufferLength = SAMPLES * 2
		self.mem_buffer.dwMaximumNumberOfIndexMarks = INDEX_ARRAY_SIZE
		dectalk.TextToSpeechOpenInMemory(self.handle, FORMAT)
		dectalk.TextToSpeechAddBuffer(self.handle, byref(self.mem_buffer))
		self.player = WavePlayer(1, caps.dwSampleRate or 11025, 16, outputDevice=config.conf["audio"]["outputDevice"])
		self.audioQueue = SimpleQueue()  # For audio and indexes.
		self.audio_thread = BgThread(self.audioQueue)
		self.audio_thread.start()

	def setup_wndproc(self):
		@WNDPROC
		def nvdaDtSoftWndProc(hwnd, msg, wParam, lParam):
			if msg == self.wmIndex:
				self._onIndexReached(lParam)
			elif msg == self.wmBuffer:
				lpBuffer = cast(lParam, POINTER(TTS_BUFFER_T))
				self.handle_buffer(lpBuffer)
			return windll.user32.DefWindowProcW(hwnd, msg, wParam, lParam)

		self.nvdaDtSoftWndCls.lpfnWndProc = nvdaDtSoftWndProc

	def handle_buffer(self, lpBuffer):
		lastmark = None
		indexes = None
		end = False
		data = string_at(lpBuffer.contents.lpData, lpBuffer.contents.dwBufferLength)
		self.audioData.write(data)
		if lpBuffer.contents.dwBufferLength == 0:
			end = True
		lpBuffer.contents.dwBufferLength = 0
		if lpBuffer.contents.dwNumberOfIndexMarks:
			indexes = lpBuffer.contents.lpIndexArray.contents
			marks = lpBuffer.contents.dwNumberOfIndexMarks
			if indexes[marks - 1].dwIndexValue == 32000:
				end = True
				if marks > 1:
					lastmark = indexes[marks - 2].dwIndexValue
				else:
					lastmark = 32000
			else:  # Index below 32K.
				lastmark = indexes[marks - 1].dwIndexValue
		if self.audioData.tell() >= SAMPLES or end:
			_bgExec(self.audioQueue, self.player.feed, self.audioData.getvalue())
			self.audioData.seek(0)
			self.audioData.truncate()
		if lastmark is not None and lastmark != 32000:
			_bgExec(self.audioQueue, self._onIndexReached, lastmark)
		if end:
			_bgExec(self.audioQueue, self._onDoneSpeaking)
		dectalk.TextToSpeechAddBuffer(self.handle, lpBuffer)

	def speak(self, speechSequence):
		textList = [
			"[:skip none",  # Kills some abbrevs.
			":mode spell off",
			":punctuation some",  # NVDA will handle punctuation.
			f"{self._dvCommands()}]",
			"[:period 0] [:comma 0]"
		]
		if self._pauses: textList.append("[:period -380] [:comma -40]")
		for item in speechSequence:
			if isinstance(item, str):
				# Prevent control strings from going into our text from input.
#				item = item.replace("[:", " ")
				textList.append(item)
			elif isinstance(item, IndexCommand):
				textList.append(f"[:index mark {item.index}]")
			elif isinstance(item, CharacterModeCommand):
				textList.append(f"[:mode spell {'on' if item.state else 'off'}]")
			elif isinstance(item, PitchCommand):
				multiplier = getattr(item, "multiplier", 1) or 1
				ap = max(50, min(350, int(round(self._ap() * multiplier))))
				textList.append(f"[:dv ap {ap}]" if multiplier != 1 else f"[:dv ap {self._ap()}]")
			elif isinstance(item, SpeechCommand):
				log.debugWarning("Unsupported speech command: %s" % item)
			else:
				log.error("Unknown speech: %s" % item)
		textList.append("[:index reply 32000]")
		dectalk.TextToSpeechSpeak(self.handle, " ".join(textList).encode("iso8859-1", "ignore"), 1)

	def cancel(self):
		# TextToSpeechReset CAN SOMETIMES cause an NVDA core freeze.
		# dectalk.TextToSpeechReset(self.handle, 0)
		clear_queue(self.audioQueue)
		self.audioData.seek(0)
		self.audioData.truncate()
		self.player.stop()

	def terminate(self):
		self.cancel()
		dectalk.TextToSpeechShutdown(self.handle)
		windll.user32.DestroyWindow(self._messageWindow)
		windll.user32.UnregisterClassW(self._messageWindowClassAtom, self.appInstance)
		self.audioData.seek(0)
		self.audioData.truncate()
		self.audioQueue.put((None, None, None))

	def pause(self, switch):
		self.player.pause(switch)

	def _ap(self):
		return int(round(self._voices[self._voice]["pitch"] * 2 ** ((self._pitchPct - 50) / 50)))

	def _pr(self):
		return int(round(self._voices[self._voice]["inflection"] * self._inflectionPct / 50))

	def _dvCommands(self):
		parts = []
		if self._pitchPct != 50:
			parts.append(f":dv ap {self._ap()}")
		if self._inflectionPct != 50:
			parts.append(f":dv pr {min(250, self._pr())}")
		return " ".join(parts)

	def _get_inflection(self):
		return self._inflectionPct

	def _set_inflection(self, inflection):
		self._inflectionPct = inflection

	def _get_pitch(self):
		return self._pitchPct

	def _set_pitch(self, pitch):
		self._pitchPct = pitch

	def _get_rate(self):
		return self._paramToPercent(self.dt_rate, self.minRate, self.maxRate)

	def _set_rate(self, rate):
		val = self._percentToParam(rate, self.minRate, self.maxRate)
		self.dt_rate = val
		dectalk.TextToSpeechSpeak(self.handle, b"[:rate %d]" % val, 1)

	def _get_volume(self):
		return int(self.dt_volume*100)

	def _set_volume(self, volume):
		val = volume/100
		self.dt_volume = val
		self.player.setVolume(all=val)

	def _get_pauses(self):
		return self._pauses

	def _set_pauses(self, pauses):
		if self._pauses==pauses: return
		self._pauses = pauses

	def _get_voice(self):
		return self._voice

	def _set_voice(self, val):
		self._voice = val
		dectalk.TextToSpeechSpeak(self.handle, f"[:n{val[0].lower()}]".encode("latin-1"), 1)

	def _get_availableVoices(self):
		voices = OrderedDict()
		for i, voice in self._voices.items():
			voices[i] = synthDriverHandler.VoiceInfo(i, voice["name"])
		return voices

	def _onIndexReached(self, index):
		synthDriverHandler.synthIndexReached.notify(synth=self, index=index)

	def _onDoneSpeaking(self):
		synthDriverHandler.synthDoneSpeaking.notify(synth=self)

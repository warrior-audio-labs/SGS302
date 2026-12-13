#include "plugin.hpp"
#include "SegmentEngine.hpp"
#include <algorithm>
#include <array>
#include <cmath>

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float sanitizef(float v) { return std::isfinite(v) ? v : 0.f; }

static std::string formatTimeSec(float t) {
	t = clampf(sanitizef(t), 0.001f, 20.f);
	if (t < 1.f)
		return string::f("%.3g ms", (double)(t * 1000.f));
	return string::f("%.3g s", (double)t);
}

struct SGS302 : Module {
	// Channel parameter fields (offsets within each channel block).
	enum Field { F_MODE = 0, F_ATTACK_TIME, F_ATTACK_ATTEN, F_DECAY_TIME, F_DECAY_ATTEN, F_MANUAL, F_COUNT };
	static constexpr int FIELD_COUNT = F_COUNT;

	enum ParamId {
		A_MODE, A_ATTACK_TIME, A_ATTACK_ATTEN, A_DECAY_TIME, A_DECAY_ATTEN, A_MANUAL,
		B_MODE, B_ATTACK_TIME, B_ATTACK_ATTEN, B_DECAY_TIME, B_DECAY_ATTEN, B_MANUAL,
		AB_QUADRATURE,
		C_MODE, C_ATTACK_TIME, C_ATTACK_ATTEN, C_DECAY_TIME, C_DECAY_ATTEN, C_MANUAL,
		D_MODE, D_ATTACK_TIME, D_ATTACK_ATTEN, D_DECAY_TIME, D_DECAY_ATTEN, D_MANUAL,
		CD_QUADRATURE,
		PARAMS_LEN
	};
	enum InputId {
		A_ATTACK_CV, A_DECAY_CV, A_CYCLE_GATE, A_TRIGGER_GATE,
		B_ATTACK_CV, B_DECAY_CV, B_CYCLE_GATE, B_TRIGGER_GATE,
		C_ATTACK_CV, C_DECAY_CV, C_CYCLE_GATE, C_TRIGGER_GATE,
		D_ATTACK_CV, D_DECAY_CV, D_CYCLE_GATE, D_TRIGGER_GATE,
		INPUTS_LEN
	};
	enum OutputId {
		A_CV_OUT, A_PULSE_OUT, B_CV_OUT, B_PULSE_OUT, AB_OR_OUT,
		C_CV_OUT, C_PULSE_OUT, D_CV_OUT, D_PULSE_OUT, CD_OR_OUT,
		OUTPUTS_LEN
	};
	enum LightId { LIGHTS_LEN };

	static int channelParam(int ch, int field) {
		int base = (ch < 2) ? ch * 6 : 13 + (ch - 2) * 6;
		return base + field;
	}
	static int pairParam(int pair) { return pair == 0 ? AB_QUADRATURE : CD_QUADRATURE; }
	static int attackCvInput(int ch) { return ch * 4 + 0; }
	static int decayCvInput(int ch) { return ch * 4 + 1; }
	static int cycleInput(int ch) { return ch * 4 + 2; }
	static int triggerInput(int ch) { return ch * 4 + 3; }
	static int cvOutput(int ch) { return ch < 2 ? ch * 2 : 5 + (ch - 2) * 2; }
	static int pulseOutput(int ch) { return cvOutput(ch) + 1; }

	float effAttackSec[4] = {0.005f, 0.005f, 0.005f, 0.005f};
	float effDecaySec[4] = {0.2f, 0.2f, 0.2f, 0.2f};

	std::array<SegmentEngine, 4> engines;
	std::array<dsp::PulseGenerator, 4> eodPulses;

	struct LogTimeQuantity : ParamQuantity {
		int channel() {
			int id = paramId;
			if (id < 6) return 0;
			if (id < 12) return 1;
			if (id < 19) return 2;
			return 3;
		}
		int fieldOffset() {
			int id = paramId;
			int ch = channel();
			int base = (ch < 2) ? ch * 6 : 13 + (ch - 2) * 6;
			return id - base;
		}
		bool isAttack() { return fieldOffset() == F_ATTACK_TIME; }
		float baseSeconds() {
			float v = clampf(sanitizef(getValue()), 0.f, 1.f);
			return 0.001f * std::pow(10000.f, v);
		}
		float displaySeconds() {
			float t = baseSeconds();
			auto* m = dynamic_cast<SGS302*>(module);
			if (m) {
				int ch = channel();
				int cvId = isAttack() ? attackCvInput(ch) : decayCvInput(ch);
				if (m->inputs[cvId].isConnected())
					t = isAttack() ? m->effAttackSec[ch] : m->effDecaySec[ch];
			}
			return t;
		}
		std::string getDisplayValueString() override {
			return formatTimeSec(displaySeconds());
		}
		float getDisplayValue() override {
			return displaySeconds();
		}
		void setDisplayValue(float seconds) override {
			float s = clampf(sanitizef(seconds), 0.001f, 10.f);
			setValue(clampf(std::log10(s / 0.001f) / 4.f, 0.f, 1.f));
		}
	};

	int intParam(int id, int lo, int hi) {
		return clamp((int)std::round(sanitizef(params[id].getValue())), lo, hi);
	}

	SGS302() {
		config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
		const char* letters = "ABCD";
		for (int ch = 0; ch < 4; ch++) {
			std::string p = string::f("Channel %c", letters[ch]);
			int modeId = channelParam(ch, F_MODE);
			configSwitch(modeId, 0.f, 2.f, 0.f, p + " mode", {"Transient", "Sustained", "Cyclic"});
			paramQuantities[modeId]->randomizeEnabled = false;

			configParam<LogTimeQuantity>(channelParam(ch, F_ATTACK_TIME), 0.f, 1.f, 0.174744f, p + " attack time");
			configParam(channelParam(ch, F_ATTACK_ATTEN), -1.f, 1.f, 1.f, p + " attack CV attenuverter", "%", -100.f, 100.f);
			configParam<LogTimeQuantity>(channelParam(ch, F_DECAY_TIME), 0.f, 1.f, 0.575257f, p + " decay time");
			configParam(channelParam(ch, F_DECAY_ATTEN), -1.f, 1.f, 1.f, p + " decay CV attenuverter", "%", -100.f, 100.f);

			int manId = channelParam(ch, F_MANUAL);
			configSwitch(manId, 0.f, 1.f, 0.f, p + " manual gate", {"Off", "On"});
			paramQuantities[manId]->randomizeEnabled = false;

			configInput(attackCvInput(ch), p + " attack CV input");
			configInput(decayCvInput(ch), p + " decay CV input");
			configInput(cycleInput(ch), p + " cycle gate input");
			configInput(triggerInput(ch), p + " trigger/gate input");
		}
		configSwitch(AB_QUADRATURE, 0.f, 1.f, 0.f, "Channels A and B quadrature", {"Off", "On"});
		paramQuantities[AB_QUADRATURE]->randomizeEnabled = false;
		configSwitch(CD_QUADRATURE, 0.f, 1.f, 0.f, "Channels C and D quadrature", {"Off", "On"});
		paramQuantities[CD_QUADRATURE]->randomizeEnabled = false;

		for (int ch = 0; ch < 4; ch++) {
			std::string p = string::f("Channel %c", letters[ch]);
			configOutput(cvOutput(ch), p + " CV output");
			configOutput(pulseOutput(ch), p + " end of decay pulse output");
		}
		configOutput(AB_OR_OUT, "Channels A and B OR output");
		configOutput(CD_OR_OUT, "Channels C and D OR output");
	}

	void onReset(const Module::ResetEvent& e) override {
		Module::onReset(e);
		for (int ch = 0; ch < 4; ch++) {
			engines[ch].reset();
			eodPulses[ch].reset();
			effAttackSec[ch] = 0.005f;
			effDecaySec[ch] = 0.2f;
		}
	}

	void process(const ProcessArgs& args) override {
		float dt = sanitizef(args.sampleTime);
		if (dt < 0.f)
			dt = 0.f;

		bool extGate[4], manualGate[4], cycleEnabled[4];
		float effAtk[4], effDec[4];
		int modes[4];
		for (int ch = 0; ch < 4; ch++) {
			modes[ch] = intParam(channelParam(ch, F_MODE), 0, 2);
			float atkBase = 0.001f * std::pow(10000.f, clampf(sanitizef(params[channelParam(ch, F_ATTACK_TIME)].getValue()), 0.f, 1.f));
			float decBase = 0.001f * std::pow(10000.f, clampf(sanitizef(params[channelParam(ch, F_DECAY_TIME)].getValue()), 0.f, 1.f));
			float atkCv = inputs[attackCvInput(ch)].isConnected() ? clampf(sanitizef(inputs[attackCvInput(ch)].getVoltage()), -10.f, 10.f) : 0.f;
			float decCv = inputs[decayCvInput(ch)].isConnected() ? clampf(sanitizef(inputs[decayCvInput(ch)].getVoltage()), -10.f, 10.f) : 0.f;
			float atkAtt = clampf(sanitizef(params[channelParam(ch, F_ATTACK_ATTEN)].getValue()), -1.f, 1.f);
			float decAtt = clampf(sanitizef(params[channelParam(ch, F_DECAY_ATTEN)].getValue()), -1.f, 1.f);
			effAtk[ch] = clampf(atkBase + atkAtt * atkCv, 0.001f, 20.f);
			effDec[ch] = clampf(decBase + decAtt * decCv, 0.001f, 20.f);
			effAttackSec[ch] = effAtk[ch];
			effDecaySec[ch] = effDec[ch];

			extGate[ch] = sanitizef(inputs[triggerInput(ch)].getVoltage()) >= 1.f;
			manualGate[ch] = sanitizef(params[channelParam(ch, F_MANUAL)].getValue()) > 0.5f;
			cycleEnabled[ch] = !inputs[cycleInput(ch)].isConnected() || sanitizef(inputs[cycleInput(ch)].getVoltage()) >= 1.f;
		}
		bool quad[2];
		quad[0] = sanitizef(params[AB_QUADRATURE].getValue()) > 0.5f;
		quad[1] = sanitizef(params[CD_QUADRATURE].getValue()) > 0.5f;

		for (int ch = 0; ch < 4; ch++) {
			engines[ch].mode = modes[ch];
			int events = engines[ch].process(dt, effAtk[ch], effDec[ch], extGate[ch], manualGate[ch], cycleEnabled[ch]);
			if (events & SegmentEngine::EVENT_END_OF_DECAY)
				eodPulses[ch].trigger(0.001f);
			if ((events & SegmentEngine::EVENT_PEAK) && (ch == 0 || ch == 2)) {
				int pair = ch / 2;
				if (quad[pair]) {
					int fol = ch + 1;
					bool folCyclicBlocked = (modes[fol] == SegmentEngine::MODE_CYCLIC) && !cycleEnabled[fol];
					if (!folCyclicBlocked)
						engines[fol].triggerFromQuadrature();
				}
			}
		}

		for (int ch = 0; ch < 4; ch++) {
			int cvOut = cvOutput(ch);
			int pulseOut = pulseOutput(ch);
			outputs[cvOut].setVoltage(clampf(engines[ch].voltage, 0.f, 10.f));
			outputs[pulseOut].setVoltage(eodPulses[ch].process(dt) ? 10.f : 0.f);
		}
		outputs[AB_OR_OUT].setVoltage(clampf(std::max(engines[0].voltage, engines[1].voltage), 0.f, 10.f));
		outputs[CD_OR_OUT].setVoltage(clampf(std::max(engines[2].voltage, engines[3].voltage), 0.f, 10.f));
	}
};

struct SGS302Widget : ModuleWidget {
	SGS302Widget(SGS302* module) {
		setModule(module);
		setPanel(createPanel(asset::plugin(pluginInstance, "res/SGS302.svg")));

		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
		addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
		addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));

		for (int ch = 0; ch < 4; ch++) {
			float ox = (ch % 2) * 210.f;
			float oy = (ch / 2) * 190.f;
			// Creation order below is the locked tab order (§4 of the design).
			addParam(createParamCentered<CKSS>(Vec(ox + 34.f, oy + 34.f), module, SGS302::channelParam(ch, SGS302::F_MODE)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(ox + 56.f, oy + 74.f), module, SGS302::channelParam(ch, SGS302::F_ATTACK_TIME)));
			addInput(createInputCentered<PJ301MPort>(Vec(ox + 32.f, oy + 142.f), module, SGS302::attackCvInput(ch)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(ox + 154.f, oy + 74.f), module, SGS302::channelParam(ch, SGS302::F_ATTACK_ATTEN)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(ox + 56.f, oy + 110.f), module, SGS302::channelParam(ch, SGS302::F_DECAY_TIME)));
			addInput(createInputCentered<PJ301MPort>(Vec(ox + 82.f, oy + 142.f), module, SGS302::decayCvInput(ch)));
			addParam(createParamCentered<RoundBlackKnob>(Vec(ox + 154.f, oy + 110.f), module, SGS302::channelParam(ch, SGS302::F_DECAY_ATTEN)));
			addInput(createInputCentered<PJ301MPort>(Vec(ox + 132.f, oy + 142.f), module, SGS302::cycleInput(ch)));
			addInput(createInputCentered<PJ301MPort>(Vec(ox + 182.f, oy + 142.f), module, SGS302::triggerInput(ch)));
			addParam(createParamCentered<CKSS>(Vec(ox + 176.f, oy + 34.f), module, SGS302::channelParam(ch, SGS302::F_MANUAL)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(ox + 56.f, oy + 170.f), module, SGS302::cvOutput(ch)));
			addOutput(createOutputCentered<PJ301MPort>(Vec(ox + 154.f, oy + 170.f), module, SGS302::pulseOutput(ch)));

			if (ch == 1) {
				addParam(createParamCentered<CKSS>(Vec(210.f, 52.f), module, SGS302::AB_QUADRATURE));
				addOutput(createOutputCentered<PJ301MPort>(Vec(210.f, 170.f), module, SGS302::AB_OR_OUT));
			}
			if (ch == 3) {
				addParam(createParamCentered<CKSS>(Vec(210.f, 242.f), module, SGS302::CD_QUADRATURE));
				addOutput(createOutputCentered<PJ301MPort>(Vec(210.f, 360.f), module, SGS302::CD_OR_OUT));
			}
		}
	}
};

Model* modelSGS302 = createModel<SGS302, SGS302Widget>("SGS302");

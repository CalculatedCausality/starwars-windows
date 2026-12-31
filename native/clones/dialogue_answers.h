#pragma once

// Adapted from hud.c (Copyright 2026 esp-cpp, MIT; see ../LICENSE).
// dialogue_tick.h supplies the current talk, level clock and HUD settings.
void addDialogAnswer(s32 text) {
    Talk *t = currentTalk;
    if (!t->on) return;
    t->asks = 1;
    if (t->count < ANSWERS) t->answers[t->count++].text = text;
    *dialogInputOwner = INPUT_TALK;
}

s32 wasDialogAnswerChosen(s32 text) {
    const Talk *t = currentTalk;
    if (!t->on) return 0;
    for (int i = 0; i < t->count; ++i) {
        if (t->answers[i].text == text && t->answers[i].taken) return 1;
    }
    return 0;
}

void markDialogAnswerHandled(void *speaker) {
    if (currentTalk->with == speaker) currentTalk->answerHandled = 1;
}

void extendDialogTimeout(void) {
    currentTalk->end = dialogClock() + 4096;
}

static int areDialogAnswersReady(void) {
    if (dialogClock() >= currentTalk->answersAt &&
        (!dialogSpeechEnabled() || !isDialogLineActive())) return 1;
    return currentTalk->answersNow;
}

static void updateDialogSelection(int delta, int actionEdges, int buttonEdges) {
    Talk *t = currentTalk;
    if (!t->on || t->wait) return;
    if (t->chosen < 0) {
        if (buttonEdges & BUTTON_UP) {
            if (--t->at < 0) t->at = t->count - 1;
            t->color = ANSWER_1;
        }
        if (buttonEdges & BUTTON_DOWN) {
            if (++t->at >= t->count) t->at = 0;
            t->color = ANSWER_1;
        }
    }
    setDialogueSkippedFlag(0);
    int confirm = (actionEdges & ACTION_USE) || (buttonEdges & BUTTON_CROSS);
    if (!confirm || t->chosen >= 0) {
        t->down = 0;
    } else if (!t->down) {
        t->down = 1;
        if (!t->asks) {
            if (!hasDialogInputPriority(5)) {
                t->speech = -1;
                setDialogueSkippedFlag(1);
            }
        } else if (!areDialogAnswersReady()) {
            t->answersNow = 1;
        } else {
            t->time = 0;
            t->color = ANSWER_2;
            t->chosen = t->at;
            playDialogSpeechIfChanged(t->answers[t->at].text, 1);
        }
    }

    // The HUD advances the shared blink clock once per answer, last to first.
    int lines = 0;
    for (int i = t->count - 1; i >= 0; --i) {
        Answer *a = &t->answers[i];
        a->color = ANSWER_PLAIN;
        t->blink += delta;
        if (i == t->chosen) {
            t->time += delta;
            if (t->time > 1024) t->answers[t->at].taken = 1;
            if (t->blink > 614) {
                t->blink = 0;
                t->color ^= ANSWER_2;
            }
            a->color = t->color;
        } else if (i == t->at) {
            if (t->blink >= 820) t->blink = 0;
            a->color = t->color;
        }
        a->lines = dialogLineCount(a->text);
        lines += a->lines;
    }
    if (dialogSubtitlesEnabled()) lines += dialogLineCount(t->text);
    t->lines = lines;
}

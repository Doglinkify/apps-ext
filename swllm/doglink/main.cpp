#include <bits/c++config.h>
#undef _GLIBCXX_EXTERN_TEMPLATE
#define _GLIBCXX_EXTERN_TEMPLATE 0

#include <cstdio>
#include <string>
#include <vector>

#include "model.h"
#include "sampler.h"
#include "../doglink/syscall.h"

#ifndef SWLLM_DLOS_MODEL_PATH
#define SWLLM_DLOS_MODEL_PATH "/res/model.gguf"
#endif

#ifndef SWLLM_DLOS_PROMPT
#define SWLLM_DLOS_PROMPT "Hello from DoglinkOS"
#endif

static bool has_chatml_support(const Model& model) {
    return model.tokenizer.token_to_id.count("<|im_start|>") &&
           model.tokenizer.token_to_id.count("<|im_end|>");
}

static std::string make_prompt(const Model& model) {
    const std::string prompt = SWLLM_DLOS_PROMPT;
    if (!has_chatml_support(model)) return prompt;
    return "<|im_start|>system\nYou are a helpful assistant."
           "<|im_end|>\n<|im_start|>user\n" + prompt +
           "<|im_end|>\n<|im_start|>assistant\n";
}

static int generate(Model& model, Sampler& sampler, const std::string& prompt,
                    int max_tokens) {
    const std::vector<int> tokens = model.tokenizer.encode(prompt, !has_chatml_support(model));
    if (tokens.empty()) {
        fprintf(stderr, "DoglinkOS: prompt encoded to zero tokens\n");
        return 1;
    }
    const int prompt_tokens = static_cast<int>(tokens.size());
    if (tokens.size() >= static_cast<std::size_t>(model.config.max_seq_len)) {
        fprintf(stderr, "DoglinkOS: prompt leaves no context for generation\n");
        return 1;
    }
    max_tokens = std::min(max_tokens, model.config.max_seq_len - prompt_tokens);
    if (!model.reserve_ctx(prompt_tokens + max_tokens)) {
        fprintf(stderr, "DoglinkOS: unable to reserve inference context\n");
        return 1;
    }

    const auto start = doglink::ticks();
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        model.forward(tokens[i], static_cast<int>(i), i + 1 == tokens.size());
        if (model.context_full) {
            fprintf(stderr, "DoglinkOS: context exhausted during prompt prefill\n");
            return 1;
        }
    }
    const auto prefill_end = doglink::ticks();
    fprintf(stderr, "DoglinkOS: generating\n");

    std::vector<int> recent;
    std::vector<int> generated;
    int next = -1;
    int pos = static_cast<int>(tokens.size());
    int count = 0;
    for (int i = 0; i < max_tokens; ++i) {
        float* logits = i == 0 ? model.logits.data() : model.forward(next, pos - 1);
        if (!logits) break;
        next = model.gpu_sample(sampler, recent, generated);
        if (next < 0) next = sampler.sample(logits, model.config.vocab_size, recent, generated);
        if (model.tokenizer.is_eos_token(next)) break;

        const std::string text = model.tokenizer.decode(next);
        fwrite(text.data(), 1, text.size(), stdout);
        fflush(stdout);
        recent.push_back(next);
        if (recent.size() > 64) recent.erase(recent.begin());
        generated.push_back(next);
        ++pos;
        ++count;
    }
    fputc('\n', stdout);
    fprintf(stderr, "DoglinkOS: generated %d tokens (prefill=%llu ticks, decode=%llu ticks)\n",
            count, static_cast<unsigned long long>(prefill_end - start),
            static_cast<unsigned long long>(doglink::ticks() - prefill_end));
    return 0;
}

extern "C" int doglink_main() {
    fprintf(stderr, "swllm.cpp for DoglinkOS\n");
    fprintf(stderr, "Backend: CPU-only; model: %s\n", SWLLM_DLOS_MODEL_PATH);

    Model model(Backend::CPU);
    if (!model.load(SWLLM_DLOS_MODEL_PATH, 0)) {
        fprintf(stderr, "DoglinkOS: failed to load GGUF model\n");
        return 1;
    }

    SamplerConfig sampler_config;
    sampler_config.temperature = 0.0f;
    sampler_config.top_k = 1;
    sampler_config.top_p = 1.0f;
    sampler_config.repeat_penalty = 1.0f;
    sampler_config.no_repeat_ngram_size = 0;
    sampler_config.seed = 1;
    Sampler sampler(sampler_config);
    return generate(model, sampler, make_prompt(model), 64);
}

// Replay a TSV with id, group and keys as its first three columns. Never select a candidate.
// Use a dictionary copy so SQLite and the decoder can open their own working files.
#include "core/input_session.h"
#include "neural/rescore_worker.h"
#include "quanpin/char_fourgram.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4)
        throw std::invalid_argument("bench_mixed DATA_COPY CASES.tsv [correction-mask]");
    const auto data = std::filesystem::absolute(argv[1]);
    const auto user = data / "user";
    const metasequoia::RuntimePaths paths{data, user, user, data};
    SentenceAssociationOptions assoc;
    assoc.language_model = (data / "sc.lm").string();
    assoc.collocation_model = (data / "wanxiang-lts-zh-hans.gram").string();
    assoc.collocation_rerank = assoc.word_lattice = assoc.google = true;
    assoc.neural_keyboard = assoc.context_candidate_rerank = true;
    if (std::filesystem::exists(data / "zh-chat.fast"))
    {
        const auto start = std::chrono::steady_clock::now();
        auto model = std::make_shared<quanpin::CharacterModel>();
        model->load(data / "zh-chat.fast");
        assoc.character_model = std::move(model);
        std::cerr << "Character LM initialization (ms) "
                  << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count()
                  << std::endl;
    }
    if (!ngram::shared_language_model(assoc.language_model).valid() ||
        !gram::shared_gram_db(assoc.collocation_model)->valid() ||
        !neural::shared_sentence_model((data / "sentence-model.safetensors").string()) ||
        !std::filesystem::is_regular_file(data / "dict_pinyin.dat") ||
        !std::filesystem::is_regular_file(data / "msime.db"))
        throw std::runtime_error("Missing model or dictionary");
    const unsigned mask = argc == 4 ? std::stoul(argv[3]) : 0;
    metasequoia::InputSession session(SchemeType::Quanpin, mask, false, true, false, paths);
    session.enable_fixed_positions();
    session.set_sentence_association(assoc);
    session.set_prefix_completion_options({true, 4, assoc.collocation_model});
    std::ifstream input(argv[2]);
    std::string line;
    if (!std::getline(input, line))
        return 2;
    std::cout << "id\tgroup\tkeys\tfirst\tsecond\tthird\tcanonical\tsegmentation\tnanoseconds\n";
    size_t count = 0;
    while (std::getline(input, line))
    {
        std::istringstream fields(line);
        std::string id, group, keys;
        std::getline(fields, id, '\t');
        std::getline(fields, group, '\t');
        std::getline(fields, keys, '\t');
        session.reset_state();
        session.reset_cache();
        neural::RescoreWorker::instance().clear();
        std::vector<long long> ns;
        for (char key : keys)
        {
            const auto start = std::chrono::steady_clock::now();
            auto result = session.handle_character(key);
            const auto stop = std::chrono::steady_clock::now();
            if (!result.handled)
                throw std::runtime_error("Unhandled input: " + keys);
            ns.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count());
        }
        const auto &words = session.candidates();
        std::cout << id << '\t' << group << '\t' << keys;
        for (size_t i = 0; i < 3; ++i)
            std::cout << '\t' << (i < words.size() ? words[i].word : "");
        std::cout << '\t' << (words.empty() ? "" : words.front().canonical_pinyin) << '\t'
                  << session.get_pinyin_segmentation_with_cases() << '\t';
        for (size_t i = 0; i < ns.size(); ++i)
            std::cout << (i ? "," : "") << ns[i];
        std::cout << '\n';
        ++count;
    }
    neural::RescoreWorker::instance().shutdown();
    return count ? 0 : 3;
}

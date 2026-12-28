// SPDX-License-Identifier: BSD-2-Clause
// Checks the lines of one stream by the rules of its content
#ifndef UTEF_STREAM_H
#define UTEF_STREAM_H

#include "fields.h"
#include "reader.h"

#include <cstdint>
#include <memory>
#include <set>
#include <string>

namespace utef {

class Stream {
public:
    // `has_data_before` says whether a stream before this one in the same file names a data file
    Stream(const Held& held, bool has_data_before) : held_(held), has_data_before_(has_data_before) {}

    // Each line has its number in the stream. These keep the first reason to refuse it, and do nothing after that
    void take_start(const json::Document& line);
    void take_line(const json::Document& line, std::uint64_t number);
    void take_end(const json::Document& line, std::uint64_t number);
    void refuse(std::uint64_t number, const std::string& why);
    // To be called for each line with the bytes up to its end, whether it can be read or not
    void check_size(std::uint64_t number, std::uint64_t size);

    bool is_refused() const noexcept { return is_refused_; }
    // Only once, at the end
    Result take_result();

private:
    // The rules of a line. They say in why_ what is wrong
    bool check_start(const json::Document& line);
    bool check_image(bool is_named);
    bool check_list(json::Value list);
    bool check_end(const json::Document& line);
    bool check_new_image();
    bool check_lines_of_outcome(Exit exit);
    bool check_line(const json::Document& line, std::uint64_t number);
    bool check_message(const json::Document& line);
    bool check_problem(const json::Document& line);
    bool check_item(const json::Document& line);
    bool check_fields_of_item();
    bool check_end_of_tree();
    bool check_outcome_line(Kind kind, const json::Document& line);
    bool check_refusal(const json::Document& line);
    bool check_log(const json::Document& line);
    bool check_run_line(Kind kind, const json::Document& line);
    bool check_module(const json::Document& line);
    bool check_call(const json::Document& line);
    bool check_handler(const json::Document& line);
    bool check_run_fields(const json::Document& line, View<Rule> rules);
    bool check_change(const json::Document& line);
    bool check_patches(json::Value item);
    bool check_fit(json::Value item, bool is_patch);

    bool check_fields(const json::Document& line, View<Rule> rules) {
        return checker_.check_line(line, rules, fields_, why_);
    }
    bool fail(const char* why) {
        why_ = why;
        return false;
    }

    // Looks for the items that the line points to in its `item`, its `items`, or the `item` of each entry there
    void find_item();
    void find_items();
    void find_items_of_question();
    void add_found(const Pointing& pointing, Found& entry);

    const Held& held_;
    const bool has_data_before_;
    FieldChecker checker_;
    Fields fields_;  // Of the line that is read now
    std::uint64_t number_ = 0;
    std::string why_;
    bool is_refused_ = false;
    bool looks_ = false;  // Whether the reader holds a tree of the image and the image itself, and looks for items

    Content content_ = Content::Tree;
    bool has_image_ = false, has_data_ = false, has_list_ = false, has_plan_ = false;
    FileId image_, data_;
    bool has_problem_ = false;
    std::shared_ptr<Tree> tree_;

    // Of an outcome
    bool has_line_number_ = false, has_refusal_ = false, has_open_question_ = false, has_written_ = false;
    std::uint64_t end_of_written_ = 0;

    // Of a run
    std::set<std::uint64_t> modules_;
    bool has_state_ = false;

    // Of changes
    std::uint64_t patches_ = 0, find_size_ = 0;

    Result result_;
};

}  // namespace utef

#endif

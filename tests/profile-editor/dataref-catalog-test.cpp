// SPDX-License-Identifier: LGPL-2.1-only
#include <gtest/gtest.h>
#include "dataref-catalog.h"

#include <stdexcept>
#include <string>

TEST(DatarefCatalog, ParsesNestedTreeAndSkipsPrefixGroups) {
    constexpr auto json = R"json({
        "drefs": {
            "name": "root",
            "children": [
                {
                    "name": "sim",
                    "children": [
                        {
                            "name": "cockpit2",
                            "children": [
                                {"name": "sim/cockpit2/electrical/bus_volts"},
                                {"name": "sim/cockpit2/radios/actuators/com1_frequency_hz"}
                            ]
                        }
                    ]
                }
            ]
        }
    })json";

    const auto paths = parse_dataref_catalog(json);
    EXPECT_EQ(paths.size(), 2u);
    EXPECT_TRUE(paths.contains("sim/cockpit2/electrical/bus_volts"));
    EXPECT_TRUE(paths.contains("sim/cockpit2/radios/actuators/com1_frequency_hz"));
    EXPECT_FALSE(paths.contains("root"));
    EXPECT_FALSE(paths.contains("sim"));
    EXPECT_FALSE(paths.contains("cockpit2"));
}

TEST(DatarefCatalog, AcceptsNullAndEmptyChildrenOnLeafNodes) {
    constexpr auto json = R"json({
        "drefs": {
            "children": [
                {"name": "sim/leaf/null_children", "children": null},
                {"name": "sim/leaf/empty_children", "children": []},
                {"name": "sim/leaf/no_children"}
            ]
        }
    })json";

    const auto paths = parse_dataref_catalog(json);
    EXPECT_EQ(paths.size(), 3u);
    EXPECT_TRUE(paths.contains("sim/leaf/null_children"));
    EXPECT_TRUE(paths.contains("sim/leaf/empty_children"));
    EXPECT_TRUE(paths.contains("sim/leaf/no_children"));
}

TEST(DatarefCatalog, KeepsFullDatarefPathOnInteriorNode) {
    constexpr auto json = R"json({
        "drefs": {
            "children": [
                {
                    "name": "sim/group/parent_dataref",
                    "children": [
                        {"name": "sim/group/child_dataref"}
                    ]
                },
                {
                    "name": "plain_group",
                    "children": [
                        {"name": "sim/other/child_dataref"}
                    ]
                }
            ]
        }
    })json";

    const auto paths = parse_dataref_catalog(json);
    EXPECT_EQ(paths.size(), 3u);
    EXPECT_TRUE(paths.contains("sim/group/parent_dataref"));
    EXPECT_TRUE(paths.contains("sim/group/child_dataref"));
    EXPECT_TRUE(paths.contains("sim/other/child_dataref"));
    EXPECT_FALSE(paths.contains("plain_group"));
}

TEST(DatarefCatalog, RejectsMalformedAndEmptyCatalogs) {
    EXPECT_THROW(parse_dataref_catalog("[]"), std::runtime_error);
    EXPECT_THROW(parse_dataref_catalog("\"scalar\""), std::runtime_error);
    EXPECT_THROW(parse_dataref_catalog("{}"), std::runtime_error);
    EXPECT_THROW(parse_dataref_catalog(R"json({"drefs": []})json"), std::runtime_error);
    EXPECT_THROW(parse_dataref_catalog(R"json({"drefs": {"children": "not-an-array"}})json"), std::runtime_error);
    EXPECT_THROW(parse_dataref_catalog(R"json({"drefs": {"children": []}})json"), std::runtime_error);
    EXPECT_THROW(parse_dataref_catalog(R"json({"drefs": {"name": ""}})json"), std::runtime_error);
}

TEST(DatarefCatalog, RejectsExcessiveNestingDepth) {
    std::string json = R"({"drefs":)";
    for(int i = 0; i < 41; ++i) {
        json += R"({"children":[)";
    }
    json += R"({"name":"sim/too/deep"})";
    for(int i = 0; i < 41; ++i) {
        json += "]}";
    }
    json += "}";

    EXPECT_THROW(parse_dataref_catalog(json), std::runtime_error);
}

TEST(DatarefCatalog, RespectsStopToken) {
    constexpr auto json = R"json({"drefs": {"name": "sim/cockpit2/electrical/bus_volts"}})json";
    std::stop_source source;
    source.request_stop();
    EXPECT_THROW(parse_dataref_catalog(json, source.get_token()), std::runtime_error);
}

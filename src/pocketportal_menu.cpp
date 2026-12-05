/* Tofu Worldview: parser for pocketportal_menu.yml (format in conf/pocketportal_menu.yml.dist). Uses fkYAML, the header-only YAML library the core ships in deps/fkYAML (include path added by mod-pocket-portal.cmake). */

#include "pocketportal_menu.h"

#include <fkYAML/node.hpp>

#include <cmath>
#include <exception>
#include <iterator>

namespace PocketPortalMenu
{
    namespace
    {
        // Mappings keep the order they are written in (std::map, fkYAML's default, would sort them by name).
        using YamlNode = fkyaml::basic_node<std::vector, fkyaml::ordered_map>;

        class Parser
        {
        public:
            Parser(Tree& tree, std::vector<std::string>& warnings, CoordCheck const& coordCheck) : _tree(tree), _warnings(warnings), _coordCheck(coordCheck) { }

            // A page's entries: a list of one-key mappings (order guaranteed by YAML) or a mapping (order as written).
            void ParseEntries(YamlNode const& value, std::int32_t parent, std::string const& where)
            {
                if (value.is_sequence())
                {
                    for (YamlNode const& item : value.as_seq())
                    {
                        if (!item.is_mapping() || item.size() != 1)
                        {
                            Warn(where + ": a list item is not a single 'Label: value' entry. Skipped.");
                            continue;
                        }

                        for (auto const& [key, child] : item.as_map())
                            ParseEntry(key, child, parent, where);
                    }
                }
                else if (value.is_mapping())
                {
                    for (auto const& [key, child] : value.as_map())
                        ParseEntry(key, child, parent, where);
                }
            }

        private:
            void Warn(std::string const& text)
            {
                _warnings.push_back(text);
            }

            static bool ToFloat(YamlNode const& n, double& out)
            {
                if (n.is_integer())
                {
                    out = double(n.get_value<std::int64_t>());
                    return true;
                }

                if (n.is_float_number())
                {
                    out = n.get_value<double>();
                    return std::isfinite(out);
                }

                return false;
            }

            static bool ToUInt(YamlNode const& n, std::uint32_t max, std::uint32_t& out)
            {
                if (!n.is_integer())
                    return false;

                std::int64_t v = n.get_value<std::int64_t>();
                if (v < 0 || v > std::int64_t(max))
                    return false;

                out = std::uint32_t(v);
                return true;
            }

            void ParseEntry(YamlNode const& key, YamlNode const& value, std::int32_t parent, std::string const& where)
            {
                if (!key.is_string() || key.get_value<std::string>().empty())
                {
                    Warn(where + ": an entry has an empty or non-text label (put the label in double quotes). Skipped.");
                    return;
                }

                std::string const label = key.get_value<std::string>();
                std::string const path = parent < 0 ? label : _tree.nodes[parent].path + " > " + label;

                if (_tree.nodes.size() >= MAX_NODES)
                {
                    if (!_full)
                        Warn("More than " + std::to_string(MAX_NODES) + " entries; '" + path + "' and every later entry are skipped.");
                    _full = true;
                    return;
                }

                Node node;
                node.label = label;
                node.path = path;
                node.parent = parent;

                bool isTeleport = value.is_sequence() && value.size() > 0 && value.as_seq().front().is_scalar();
                bool isPage = value.is_mapping() || (value.is_sequence() && !isTeleport);

                if (isTeleport)
                {
                    YamlNode::sequence_type const& seq = value.as_seq();
                    double c[5];
                    bool ok = (seq.size() == 5 || seq.size() == 6) && ToUInt(seq[0], 0xFFFFFFFFu, node.mapId);
                    for (std::size_t i = 1; ok && i < 5; ++i)
                        ok = ToFloat(seq[i], c[i]);

                    if (!ok)
                    {
                        Warn("'" + path + "': teleport value must be [map, x, y, z, orientation] or [map, x, y, z, orientation, icon], all numbers. Skipped.");
                        return;
                    }

                    node.x = float(c[1]);
                    node.y = float(c[2]);
                    node.z = float(c[3]);
                    node.o = float(c[4]);

                    if (_coordCheck && !_coordCheck(node.x, node.y, node.z, node.o))
                    {
                        Warn("'" + path + "': coordinates are outside the map grid. Skipped.");
                        return;
                    }

                    node.teleport = true;
                    node.icon = ICON_TELEPORT;
                    if (seq.size() == 6 && (!ToUInt(seq[5], MAX_ICON, node.icon) || node.icon == 14 || node.icon == 15))
                    {
                        Warn("'" + path + "': icon must be a whole number from 0 to 20, not 14 or 15. Using 2.");
                        node.icon = ICON_TELEPORT;
                    }
                }
                else if (!isPage)
                {
                    Warn("'" + path + "': value is neither a teleport list [map, x, y, z, orientation] nor a submenu. Skipped.");
                    return;
                }

                std::uint32_t const index = std::uint32_t(_tree.nodes.size());
                std::vector<std::uint32_t>& siblings = parent < 0 ? _tree.rootChildren : _tree.nodes[parent].children;
                std::size_t const limit = parent < 0 ? MAX_ROOT_BUTTONS : MAX_PAGE_BUTTONS;
                if (siblings.size() >= limit)
                {
                    Warn("'" + path + "': its page already has " + std::to_string(limit) + " buttons, the most the client shows. Skipped.");
                    return;
                }

                // siblings can be a member of a node in _tree.nodes, so use it before nodes.push_back, which can move every node.
                siblings.push_back(index);
                _tree.nodes.push_back(node);

                if (isPage)
                {
                    bool empty = value.size() == 0;
                    ParseEntries(value, std::int32_t(index), "'" + path + "'");
                    if (empty)
                        Warn("'" + path + "': submenu is empty (it shows only Back).");
                }
            }

            Tree& _tree;
            std::vector<std::string>& _warnings;
            CoordCheck const& _coordCheck;
            bool _full = false;
        };
    }

    bool Parse(std::istream& in, Tree& tree, std::vector<std::string>& warnings, std::string& error, CoordCheck const& coordCheck)
    {
        tree.nodes.clear();
        tree.rootChildren.clear();

        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());

        YamlNode root;
        try
        {
            root = YamlNode::deserialize(text);
        }
        catch (std::exception const& e)
        {
            error = std::string("YAML error: ") + e.what();
            return false;
        }

        if (!root.is_sequence() && !root.is_mapping())
        {
            error = "the file's top level must be a list of 'Label: value' entries (or a mapping).";
            return false;
        }

        try
        {
            Parser(tree, warnings, coordCheck).ParseEntries(root, -1, "top level");
        }
        catch (std::exception const& e)
        {
            error = std::string("YAML error: ") + e.what();
            return false;
        }

        return true;
    }
}

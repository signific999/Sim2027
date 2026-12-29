#pragma once
#include "src/vehicles/vehicles.h"
namespace pilot
{
namespace fs = std::filesystem;
struct Element
{
    string tag, text;
    map<string, string> attrs;
    vector<Element> children;
    string attr(string key, string fallback = "") const
    {
        auto it = attrs.find(key);
        return it == attrs.end() ? fallback : it->second;
    }
    const Element &child(string name) const
    {
        for (auto &n : children)
            if (n.tag == name)
                return n;
        static const Element missing;
        return missing;
    }
    static Element read(fs::path file)
    {
        if (!fs::is_regular_file(file))
            throw runtime_error("Missing XML file " + file.string());
        ComPtr<IStream> stream;
        DX(SHCreateStreamOnFileEx(file.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE, 0, FALSE, nullptr, &stream));
        ComPtr<IXmlReader> xml;
        DX(CreateXmlReader(__uuidof(IXmlReader), reinterpret_cast<void **>(xml.GetAddressOf()), nullptr));
        DX(xml->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit));
        DX(xml->SetInput(stream.Get()));
        Element doc;
        vector<Element *> stack{&doc};
        XmlNodeType type;
        HRESULT hr;
        while ((hr = xml->Read(&type)) == S_OK)
        {
            const wchar_t *w;
            if (type == XmlNodeType_Element)
            {
                DX(xml->GetLocalName(&w, nullptr));
                auto &e = stack.back()->children.emplace_back();
                e.tag = fleet::utf8(w);
                bool empty = xml->IsEmptyElement();
                while (xml->MoveToNextAttribute() == S_OK)
                {
                    DX(xml->GetLocalName(&w, nullptr));
                    auto k = fleet::utf8(w);
                    DX(xml->GetValue(&w, nullptr));
                    e.attrs[k] = fleet::utf8(w);
                }
                xml->MoveToElement();
                if (!empty)
                    stack.push_back(&e);
            }
            else if (type == XmlNodeType_EndElement)
                stack.pop_back();
            else if (type == XmlNodeType_Text || type == XmlNodeType_CDATA)
            {
                DX(xml->GetValue(&w, nullptr));
                stack.back()->text += fleet::utf8(w);
            }
        }
        if (FAILED(hr) || doc.children.size() != 1)
            throw runtime_error("Invalid XML in " + file.string());
        return std::move(doc.children[0]);
    }
};
} // namespace pilot

inline bool fleet::defaultVariant(const fs::path &path){
    try{
        auto root=pilot::Element::read(path);
        return root.attr("DefaultVariant")=="true"||root.child("Simulation").child("DefaultVariant").text=="true";
    }catch(const exception&){return false;}
}

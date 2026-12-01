#ifndef analysis_utils_ROOT_PDFCanvas_hpp
#define analysis_utils_ROOT_PDFCanvas_hpp

// ROOT
#include <TCanvas.h>
#include <TString.h> 
// fmt
#include <fmt/printf.h>
#include <fmt/format.h>
// stdlib
#include <string>
#include <memory> 
#include <stdexcept> 
#include <cstdio> 
#include <cstddef> 

namespace analysis_utils
{
namespace ROOT
{


/// @brief Basic class that wraps a TCanvas object, and can write an aribtrary number of PDF pages under the given path. Re-writing to the same PDF in different ROOT sessions (truncates) the old PDF.
class PDFCanvas {
private: 

    TCanvas* canvas{nullptr}; 
    std::string path; 
    std::size_t n_pages{0}; 

public:

    PDFCanvas(std::string _path) : path{_path} {    
        
        // check if it has the proper file extension 
        if (path.size() < 4 || (path.substr(path.size()-4) != ".pdf")) {
            throw std::invalid_argument(fmt::format("in <PDFWriter::new_pdf(string)>:"
                " path provided '{}' is invalid, must end with '.pdf'", path
            ));
        }
        canvas = new TCanvas; 
    }    

    ~PDFCanvas() {
        if (!canvas) {
            throw std::logic_error("in <PDFCanvas(dtor)>: canvas ptr is null."); 
        }
        
        fmt::printf("in <PDFCanvas(dtor)>: saving pdf '{}', which has {} pages.\n", path, n_pages); 
        canvas->Print(TString(path+"]"));
    }

    /// @return ptr to underlying TCanvas
    TCanvas* operator()(void) { return canvas; }


    void write_page() {

        if (!canvas) {
            throw std::logic_error("in <PDFCanvas::write_page>: canvas ptr is null."); 
        }

        canvas->Modified(); 
        canvas->Update(); 
        
        if (n_pages < 1) {
            canvas->Print(TString(path+"[")); 
        } else {
            canvas->Print(TString(path)); 
        }
        ++n_pages; 
    }
};


}
}


#endif
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

    enum class FuelType { Petrol, Diesel, Electric, Hybrid };
    enum class BodyType { Passenger, Suv };
    enum class SortKey { PriceAscending, PriceDescending, Power, Consumption, Range, Score };

    struct InputClosed {};

    template <typename T>
    std::string toText(T value) {
        std::ostringstream stream;
        stream << value;
        return stream.str();
    }

    std::string trim(const std::string& text) {
        size_t begin = 0;
        while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin]))) {
            ++begin;
        }
        size_t end = text.size();
        while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1]))) {
            --end;
        }
        return text.substr(begin, end - begin);
    }

    std::string toLowerAscii(std::string text) {
        for (size_t i = 0; i < text.size(); ++i) {
            text[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
        }
        return text;
    }

    std::vector<std::string> splitFields(const std::string& line, char separator) {
        std::vector<std::string> fields;
        std::string current;
        for (size_t i = 0; i < line.size(); ++i) {
            if (line[i] == separator) {
                fields.push_back(trim(current));
                current.clear();
            }
            else {
                current += line[i];
            }
        }
        fields.push_back(trim(current));
        return fields;
    }

    bool parseInteger(const std::string& text, int& value) {
        std::string cleaned = trim(text);
        if (cleaned.empty()) {
            return false;
        }
        char* end = nullptr;
        errno = 0;
        long parsed = std::strtol(cleaned.c_str(), &end, 10);
        if (*end != '\0' || errno == ERANGE || parsed < INT_MIN || parsed > INT_MAX) {
            return false;
        }
        value = static_cast<int>(parsed);
        return true;
    }

    bool parseDecimal(const std::string& text, double& value) {
        std::string cleaned = trim(text);
        if (cleaned.empty()) {
            return false;
        }
        std::replace(cleaned.begin(), cleaned.end(), ',', '.');
        char* end = nullptr;
        errno = 0;
        double parsed = std::strtod(cleaned.c_str(), &end);
        if (*end != '\0' || errno == ERANGE || !std::isfinite(parsed)) {
            return false;
        }
        value = parsed;
        return true;
    }

    std::string formatTrimmed(double value, int maxDecimals) {
        std::ostringstream stream;
        stream << std::fixed << std::setprecision(maxDecimals) << value;
        std::string text = stream.str();
        if (text.find('.') != std::string::npos) {
            while (!text.empty() && text[text.size() - 1] == '0') {
                text.erase(text.size() - 1);
            }
            if (!text.empty() && text[text.size() - 1] == '.') {
                text.erase(text.size() - 1);
            }
        }
        return text;
    }

    std::string formatPrice(double price) {
        long long rounded = static_cast<long long>(std::floor(price + 0.5));
        std::string digits = toText(rounded);
        std::string result;
        int counter = 0;
        for (int i = static_cast<int>(digits.size()) - 1; i >= 0; --i) {
            result.insert(result.begin(), digits[static_cast<size_t>(i)]);
            ++counter;
            if (counter % 3 == 0 && i > 0) {
                result.insert(result.begin(), '.');
            }
        }
        return result;
    }

    size_t displayLength(const std::string& text) {
        size_t length = 0;
        for (size_t i = 0; i < text.size(); ++i) {
            if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) {
                ++length;
            }
        }
        return length;
    }

    std::string fitText(const std::string& text, size_t width) {
        if (displayLength(text) <= width) {
            return text;
        }
        std::string result;
        size_t count = 0;
        size_t i = 0;
        while (i < text.size() && count + 1 < width) {
            unsigned char lead = static_cast<unsigned char>(text[i]);
            size_t length = 1;
            if (lead >= 0xF0) {
                length = 4;
            }
            else if (lead >= 0xE0) {
                length = 3;
            }
            else if (lead >= 0xC0) {
                length = 2;
            }
            result += text.substr(i, length);
            i += length;
            ++count;
        }
        return result + ".";
    }

    std::string padRight(const std::string& text, size_t width) {
        std::string fitted = fitText(text, width);
        return fitted + std::string(width - displayLength(fitted), ' ');
    }

    std::string padLeft(const std::string& text, size_t width) {
        std::string fitted = fitText(text, width);
        return std::string(width - displayLength(fitted), ' ') + fitted;
    }

    std::string fuelName(FuelType fuel) {
        switch (fuel) {
        case FuelType::Petrol: return "Benzin";
        case FuelType::Diesel: return "Dizel";
        case FuelType::Electric: return "Elektrik";
        case FuelType::Hybrid: return "Hibrit";
        }
        return "Bilinmiyor";
    }

    bool parseFuel(const std::string& text, FuelType& fuel) {
        std::string cleaned = toLowerAscii(trim(text));
        if (cleaned == "benzin") {
            fuel = FuelType::Petrol;
        }
        else if (cleaned == "dizel") {
            fuel = FuelType::Diesel;
        }
        else if (cleaned == "elektrik") {
            fuel = FuelType::Electric;
        }
        else if (cleaned == "hibrit") {
            fuel = FuelType::Hybrid;
        }
        else {
            return false;
        }
        return true;
    }

    FuelType fuelFromMenuNumber(int number) {
        switch (number) {
        case 1: return FuelType::Petrol;
        case 2: return FuelType::Diesel;
        case 3: return FuelType::Electric;
        default: return FuelType::Hybrid;
        }
    }

    BodyType bodyFromMenuNumber(int number) {
        return number == 1 ? BodyType::Passenger : BodyType::Suv;
    }

    class Vehicle {
    public:
        Vehicle(int id, const std::string& brand, const std::string& model, double price,
            int horsepower, FuelType fuel, double consumption, int rangeKm)
            : id_(id), brand_(brand), model_(model), price_(price), horsepower_(horsepower),
            fuel_(fuel), consumption_(consumption), rangeKm_(rangeKm) {
        }

        virtual ~Vehicle() {}

        virtual BodyType bodyType() const = 0;
        virtual std::string typeName() const = 0;
        virtual std::string extraSummary() const = 0;
        virtual std::string extraCsv() const = 0;
        virtual std::string extraPrompt() const = 0;
        virtual bool applyExtra(const std::string& text) = 0;
        virtual double typeBonus(std::string& reason) const = 0;
        virtual Vehicle* clone() const = 0;

        int id() const { return id_; }
        const std::string& brand() const { return brand_; }
        const std::string& model() const { return model_; }
        double price() const { return price_; }
        int horsepower() const { return horsepower_; }
        FuelType fuel() const { return fuel_; }
        double consumption() const { return consumption_; }
        int rangeKm() const { return rangeKm_; }

        void setBrand(const std::string& value) { brand_ = value; }
        void setModel(const std::string& value) { model_ = value; }
        void setPrice(double value) { price_ = value; }
        void setHorsepower(int value) { horsepower_ = value; }
        void setFuel(FuelType value) { fuel_ = value; }
        void setConsumption(double value) { consumption_ = value; }
        void setRangeKm(int value) { rangeKm_ = value; }

        bool isElectric() const { return fuel_ == FuelType::Electric; }
        std::string consumptionUnit() const { return isElectric() ? "kWh/100km" : "L/100km"; }
        std::string displayName() const { return brand_ + " " + model_; }

    private:
        int id_;
        std::string brand_;
        std::string model_;
        double price_;
        int horsepower_;
        FuelType fuel_;
        double consumption_;
        int rangeKm_;
    };

    class PassengerCar : public Vehicle {
    public:
        PassengerCar(int id, const std::string& brand, const std::string& model, double price,
            int horsepower, FuelType fuel, double consumption, int rangeKm,
            int trunkLiters)
            : Vehicle(id, brand, model, price, horsepower, fuel, consumption, rangeKm),
            trunkLiters_(trunkLiters) {
        }

        BodyType bodyType() const { return BodyType::Passenger; }
        std::string typeName() const { return "Binek"; }
        std::string extraSummary() const { return "Bagaj " + toText(trunkLiters_) + " L"; }
        std::string extraCsv() const { return toText(trunkLiters_); }
        std::string extraPrompt() const { return "Bagaj hacmi (litre, 100-2000)"; }

        bool applyExtra(const std::string& text) {
            int value = 0;
            if (!parseInteger(text, value) || value < 100 || value > 2000) {
                return false;
            }
            trunkLiters_ = value;
            return true;
        }

        double typeBonus(std::string& reason) const {
            double limit = isElectric() ? 16.0 : 5.5;
            if (consumption() <= limit) {
                reason = "Binek gövde tipi ve düşük tüketimi şehir içi kullanım için avantajlı";
                return 5.0;
            }
            reason.clear();
            return 0.0;
        }

        Vehicle* clone() const { return new PassengerCar(*this); }

    private:
        int trunkLiters_;
    };

    class SportUtilityVehicle : public Vehicle {
    public:
        SportUtilityVehicle(int id, const std::string& brand, const std::string& model,
            double price, int horsepower, FuelType fuel, double consumption,
            int rangeKm, bool fourWheelDrive)
            : Vehicle(id, brand, model, price, horsepower, fuel, consumption, rangeKm),
            fourWheelDrive_(fourWheelDrive) {
        }

        BodyType bodyType() const { return BodyType::Suv; }
        std::string typeName() const { return "SUV"; }
        std::string extraSummary() const { return fourWheelDrive_ ? "4x4" : "4x2"; }
        std::string extraCsv() const { return fourWheelDrive_ ? "1" : "0"; }
        std::string extraPrompt() const { return "Dört çeker mi? (e/h)"; }

        bool applyExtra(const std::string& text) {
            std::string cleaned = toLowerAscii(trim(text));
            if (cleaned == "1" || cleaned == "e" || cleaned == "evet") {
                fourWheelDrive_ = true;
                return true;
            }
            if (cleaned == "0" || cleaned == "h" || cleaned == "hayir" || cleaned == "hayır") {
                fourWheelDrive_ = false;
                return true;
            }
            return false;
        }

        double typeBonus(std::string& reason) const {
            if (fourWheelDrive_) {
                reason = "Dört çeker yapısı zorlu yol ve hava koşullarında avantaj sağlar";
                return 5.0;
            }
            reason.clear();
            return 0.0;
        }

        Vehicle* clone() const { return new SportUtilityVehicle(*this); }

    private:
        bool fourWheelDrive_;
    };

    std::unique_ptr<Vehicle> createVehicle(BodyType body, int id, const std::string& brand,
        const std::string& model, double price,
        int horsepower, FuelType fuel, double consumption,
        int rangeKm) {
        if (body == BodyType::Passenger) {
            return std::unique_ptr<Vehicle>(new PassengerCar(id, brand, model, price, horsepower,
                fuel, consumption, rangeKm, 400));
        }
        return std::unique_ptr<Vehicle>(new SportUtilityVehicle(id, brand, model, price, horsepower,
            fuel, consumption, rangeKm, false));
    }

    std::string validateVehicle(const Vehicle& vehicle) {
        if (vehicle.id() <= 0) {
            return "ID pozitif bir sayı olmalıdır.";
        }
        if (vehicle.brand().empty() || vehicle.model().empty()) {
            return "Marka ve model boş olamaz.";
        }
        if (vehicle.brand().find(',') != std::string::npos ||
            vehicle.model().find(',') != std::string::npos) {
            return "Marka ve model virgül içeremez.";
        }
        if (vehicle.price() <= 0 || vehicle.price() > 1000000000.0) {
            return "Fiyat 0 ile 1.000.000.000 TL arasında olmalıdır.";
        }
        if (vehicle.horsepower() < 1 || vehicle.horsepower() > 2000) {
            return "Beygir gücü 1 ile 2000 arasında olmalıdır.";
        }
        if (vehicle.consumption() <= 0 || vehicle.consumption() > 100) {
            return "Tüketim 0 ile 100 arasında olmalıdır.";
        }
        if (vehicle.isElectric()) {
            if (vehicle.rangeKm() < 50 || vehicle.rangeKm() > 2000) {
                return "Elektrikli araç menzili 50 ile 2000 km arasında olmalıdır.";
            }
        }
        else if (vehicle.rangeKm() != 0) {
            return "Elektrikli olmayan araçlarda menzil 0 olmalıdır.";
        }
        return "";
    }

    class VehicleRepository {
    public:
        explicit VehicleRepository(const std::string& path) : path_(path), nextId_(1) {}

        bool load(std::string& report) {
            items_.clear();
            nextId_ = 1;
            std::ifstream input(path_.c_str());
            if (!input.is_open()) {
                report = "Veri dosyası bulunamadı (" + path_ +
                    "). Boş envanterle başlandı; ilk kayıt işleminde dosya oluşturulacak.";
                return false;
            }
            std::ostringstream problems;
            int rejected = 0;
            int lineNumber = 0;
            bool headerChecked = false;
            std::string line;
            while (std::getline(input, line)) {
                ++lineNumber;
                std::string cleaned = trim(line);
                if (cleaned.empty()) {
                    continue;
                }
                if (!headerChecked) {
                    headerChecked = true;
                    if (toLowerAscii(cleaned).compare(0, 3, "id,") == 0) {
                        continue;
                    }
                }
                std::unique_ptr<Vehicle> vehicle;
                std::string error;
                if (!parseRecord(cleaned, vehicle, error)) {
                    ++rejected;
                    if (rejected <= 5) {
                        problems << "  Satır " << lineNumber << ": " << error << "\n";
                    }
                    continue;
                }
                if (find(vehicle->id()) != nullptr) {
                    ++rejected;
                    if (rejected <= 5) {
                        problems << "  Satır " << lineNumber << ": " << vehicle->id()
                            << " numaralı ID daha önce kullanılmış.\n";
                    }
                    continue;
                }
                if (vehicle->id() >= nextId_) {
                    nextId_ = vehicle->id() + 1;
                }
                items_.push_back(std::move(vehicle));
            }
            std::ostringstream summary;
            summary << items_.size() << " araç yüklendi.";
            if (rejected > 0) {
                summary << " " << rejected << " hatalı satır atlandı"
                    << (rejected > 5 ? " (ilk 5 tanesi gösteriliyor)" : "") << ":\n"
                    << problems.str();
            }
            report = summary.str();
            return true;
        }

        bool save(std::string& error) const {
            std::string temporaryPath = path_ + ".tmp";
            {
                std::ofstream output(temporaryPath.c_str());
                if (!output.is_open()) {
                    error = "Dosya yazılamadı: " + temporaryPath +
                        " (klasörün mevcut ve yazılabilir olduğundan emin olun).";
                    return false;
                }
                output << "id,tip,marka,model,fiyat,beygir,yakit,tuketim,menzil,ekstra\n";
                for (size_t i = 0; i < items_.size(); ++i) {
                    const Vehicle& v = *items_[i];
                    output << v.id() << "," << v.typeName() << "," << v.brand() << ","
                        << v.model() << "," << formatTrimmed(v.price(), 0) << ","
                        << v.horsepower() << "," << fuelName(v.fuel()) << ","
                        << formatTrimmed(v.consumption(), 2) << "," << v.rangeKm() << ","
                        << v.extraCsv() << "\n";
                }
                output.flush();
                if (!output.good()) {
                    error = "Dosyaya yazma sırasında hata oluştu.";
                    return false;
                }
            }
            std::remove(path_.c_str());
            if (std::rename(temporaryPath.c_str(), path_.c_str()) != 0) {
                error = "Geçici dosya asıl dosyaya dönüştürülemedi. Veriler " + temporaryPath +
                    " dosyasında duruyor.";
                return false;
            }
            return true;
        }

        int add(std::unique_ptr<Vehicle> vehicle) {
            int id = vehicle->id();
            if (id >= nextId_) {
                nextId_ = id + 1;
            }
            items_.push_back(std::move(vehicle));
            return id;
        }

        int takeNextId() { return nextId_++; }

        bool remove(int id) {
            for (size_t i = 0; i < items_.size(); ++i) {
                if (items_[i]->id() == id) {
                    items_.erase(items_.begin() + static_cast<long>(i));
                    return true;
                }
            }
            return false;
        }

        bool replace(std::unique_ptr<Vehicle> vehicle) {
            for (size_t i = 0; i < items_.size(); ++i) {
                if (items_[i]->id() == vehicle->id()) {
                    items_[i] = std::move(vehicle);
                    return true;
                }
            }
            return false;
        }

        Vehicle* find(int id) const {
            for (size_t i = 0; i < items_.size(); ++i) {
                if (items_[i]->id() == id) {
                    return items_[i].get();
                }
            }
            return nullptr;
        }

        std::vector<const Vehicle*> all() const {
            std::vector<const Vehicle*> result;
            for (size_t i = 0; i < items_.size(); ++i) {
                result.push_back(items_[i].get());
            }
            return result;
        }

        size_t size() const { return items_.size(); }
        bool empty() const { return items_.empty(); }
        const std::string& path() const { return path_; }

    private:
        bool parseRecord(const std::string& line, std::unique_ptr<Vehicle>& result,
            std::string& error) const {
            std::vector<std::string> fields = splitFields(line, ',');
            if (fields.size() != 10) {
                error = "10 alan beklenirken " + toText(fields.size()) + " alan bulundu.";
                return false;
            }
            int id = 0;
            int horsepower = 0;
            int rangeKm = 0;
            double price = 0;
            double consumption = 0;
            FuelType fuel = FuelType::Petrol;
            if (!parseInteger(fields[0], id)) {
                error = "ID sayı değil.";
                return false;
            }
            BodyType body = BodyType::Passenger;
            std::string typeText = toLowerAscii(fields[1]);
            if (typeText == "binek") {
                body = BodyType::Passenger;
            }
            else if (typeText == "suv") {
                body = BodyType::Suv;
            }
            else {
                error = "Bilinmeyen araç tipi: " + fields[1];
                return false;
            }
            if (!parseDecimal(fields[4], price)) {
                error = "Fiyat sayı değil.";
                return false;
            }
            if (!parseInteger(fields[5], horsepower)) {
                error = "Beygir gücü sayı değil.";
                return false;
            }
            if (!parseFuel(fields[6], fuel)) {
                error = "Bilinmeyen yakıt türü: " + fields[6];
                return false;
            }
            if (!parseDecimal(fields[7], consumption)) {
                error = "Tüketim sayı değil.";
                return false;
            }
            if (!parseInteger(fields[8], rangeKm)) {
                error = "Menzil sayı değil.";
                return false;
            }
            std::unique_ptr<Vehicle> vehicle =
                createVehicle(body, id, fields[2], fields[3], price, horsepower, fuel,
                    consumption, rangeKm);
            if (!vehicle->applyExtra(fields[9])) {
                error = "Ek özellik değeri geçersiz: " + fields[9];
                return false;
            }
            std::string validation = validateVehicle(*vehicle);
            if (!validation.empty()) {
                error = validation;
                return false;
            }
            result = std::move(vehicle);
            return true;
        }

        std::string path_;
        int nextId_;
        std::vector<std::unique_ptr<Vehicle> > items_;
    };

    struct Preferences {
        double budget;
        bool hasFuel;
        FuelType fuel;
        bool hasBody;
        BodyType body;
        bool hasMinHorsepower;
        int minHorsepower;
        bool hasMaxFuelConsumption;
        double maxFuelConsumption;
        bool hasMaxElectricConsumption;
        double maxElectricConsumption;
        bool hasMinRange;
        int minRange;

        Preferences()
            : budget(0), hasFuel(false), fuel(FuelType::Petrol), hasBody(false),
            body(BodyType::Passenger), hasMinHorsepower(false), minHorsepower(0),
            hasMaxFuelConsumption(false), maxFuelConsumption(0),
            hasMaxElectricConsumption(false), maxElectricConsumption(0), hasMinRange(false),
            minRange(0) {
        }
    };

    struct ScoredVehicle {
        const Vehicle* vehicle;
        double score;
        std::vector<std::string> reasons;
    };

    bool matchesPreferences(const Vehicle& vehicle, const Preferences& prefs) {
        if (vehicle.price() > prefs.budget) {
            return false;
        }
        if (prefs.hasFuel && vehicle.fuel() != prefs.fuel) {
            return false;
        }
        if (prefs.hasBody && vehicle.bodyType() != prefs.body) {
            return false;
        }
        if (prefs.hasMinHorsepower && vehicle.horsepower() < prefs.minHorsepower) {
            return false;
        }
        if (prefs.hasMinRange && (!vehicle.isElectric() || vehicle.rangeKm() < prefs.minRange)) {
            return false;
        }
        if (vehicle.isElectric()) {
            if (prefs.hasMaxElectricConsumption &&
                vehicle.consumption() > prefs.maxElectricConsumption) {
                return false;
            }
        }
        else if (prefs.hasMaxFuelConsumption &&
            vehicle.consumption() > prefs.maxFuelConsumption) {
            return false;
        }
        return true;
    }

    std::vector<const Vehicle*> filterVehicles(const std::vector<const Vehicle*>& source,
        const Preferences& prefs) {
        std::vector<const Vehicle*> result;
        for (size_t i = 0; i < source.size(); ++i) {
            if (matchesPreferences(*source[i], prefs)) {
                result.push_back(source[i]);
            }
        }
        return result;
    }

    bool scoreIsBetter(const ScoredVehicle& left, const ScoredVehicle& right) {
        if (std::fabs(left.score - right.score) > 1e-9) {
            return left.score > right.score;
        }
        if (left.vehicle->price() != right.vehicle->price()) {
            return left.vehicle->price() < right.vehicle->price();
        }
        return left.vehicle->id() < right.vehicle->id();
    }

    std::vector<ScoredVehicle> scoreVehicles(const std::vector<const Vehicle*>& candidates,
        const Preferences& prefs) {
        std::vector<ScoredVehicle> scored;
        if (candidates.empty()) {
            return scored;
        }
        int maxHorsepower = 0;
        int maxRange = 0;
        double minFuelConsumption = 1e18;
        double minElectricConsumption = 1e18;
        for (size_t i = 0; i < candidates.size(); ++i) {
            const Vehicle& v = *candidates[i];
            maxHorsepower = (std::max)(maxHorsepower, v.horsepower());
            if (v.isElectric()) {
                maxRange = (std::max)(maxRange, v.rangeKm());
                minElectricConsumption = (std::min)(minElectricConsumption, v.consumption());
            }
            else {
                minFuelConsumption = (std::min)(minFuelConsumption, v.consumption());
            }
        }

        const double priceWeight = 35.0;
        const double powerWeight = 25.0;
        const double consumptionWeight = 25.0;
        const double rangeWeight = 15.0;
        const double powerReference = 300.0;
        const double fuelConsumptionReference = 12.0;
        const double electricConsumptionReference = 30.0;
        const double rangeReference = 600.0;
        int fuelCandidateCount = 0;
        int electricCandidateCount = 0;
        for (size_t i = 0; i < candidates.size(); ++i) {
            if (candidates[i]->isElectric()) {
                ++electricCandidateCount;
            }
            else {
                ++fuelCandidateCount;
            }
        }

        for (size_t i = 0; i < candidates.size(); ++i) {
            const Vehicle& v = *candidates[i];
            double totalWeight = priceWeight + powerWeight + consumptionWeight;
            if (v.isElectric()) {
                totalWeight += rangeWeight;
            }

            double priceRatio = v.price() / prefs.budget;
            double priceComponent = (std::max)(0.0, (std::min)(1.0, 1.0 - 0.8 * priceRatio));
            double powerComponent = (std::min)(1.0, static_cast<double>(v.horsepower()) / powerReference);
            double consumptionReference = v.isElectric() ? electricConsumptionReference
                : fuelConsumptionReference;
            double consumptionComponent =
                (std::max)(0.0, (std::min)(1.0, 1.0 - v.consumption() / consumptionReference));
            double rangeComponent = 0.0;
            if (v.isElectric()) {
                rangeComponent = (std::min)(1.0, static_cast<double>(v.rangeKm()) / rangeReference);
            }

            double pricePoints = priceComponent * priceWeight / totalWeight * 100.0;
            double powerPoints = powerComponent * powerWeight / totalWeight * 100.0;
            double consumptionPoints = consumptionComponent * consumptionWeight / totalWeight * 100.0;
            double rangePoints = v.isElectric() ? rangeComponent * rangeWeight / totalWeight * 100.0 : 0.0;

            std::string bonusReason;
            double bonus = v.typeBonus(bonusReason);

            ScoredVehicle entry;
            entry.vehicle = &v;
            entry.score = (std::min)(100.0, pricePoints + powerPoints + consumptionPoints +
                rangePoints + bonus);

            std::ostringstream priceText;
            priceText << "Fiyat " << formatPrice(v.price()) << " TL ile bütçenizin %"
                << static_cast<int>(std::floor(priceRatio * 100.0 + 0.5))
                << "'i kadar (" << formatTrimmed(pricePoints, 1) << " puan)";
            entry.reasons.push_back(priceText.str());

            std::ostringstream powerText;
            powerText << v.horsepower() << " BG güç";
            if (candidates.size() > 1 && v.horsepower() == maxHorsepower) {
                powerText << " ile uygun adaylar arasında en güçlü araç";
            }
            powerText << " (" << formatTrimmed(powerPoints, 1) << " puan)";
            entry.reasons.push_back(powerText.str());

            double groupMin = v.isElectric() ? minElectricConsumption : minFuelConsumption;
            std::ostringstream consumptionText;
            consumptionText << formatTrimmed(v.consumption(), 2) << " " << v.consumptionUnit()
                << " tüketim";
            int groupCount = v.isElectric() ? electricCandidateCount : fuelCandidateCount;
            if (groupCount > 1 && v.consumption() == groupMin) {
                consumptionText << " ile aynı enerji türündeki adaylar arasında en düşük tüketim";
            }
            consumptionText << " (" << formatTrimmed(consumptionPoints, 1) << " puan)";
            entry.reasons.push_back(consumptionText.str());

            if (v.isElectric()) {
                std::ostringstream rangeText;
                rangeText << v.rangeKm() << " km menzil";
                if (electricCandidateCount > 1 && v.rangeKm() == maxRange) {
                    rangeText << " ile uygun adaylar arasında en uzun menzil";
                }
                rangeText << " (" << formatTrimmed(rangePoints, 1) << " puan)";
                entry.reasons.push_back(rangeText.str());
            }
            if (bonus > 0) {
                entry.reasons.push_back(bonusReason + " (+" + formatTrimmed(bonus, 1) + " puan)");
            }
            scored.push_back(entry);
        }
        std::sort(scored.begin(), scored.end(), scoreIsBetter);
        return scored;
    }

    bool idAscending(const Vehicle* left, const Vehicle* right) {
        return left->id() < right->id();
    }

    void sortVehicles(std::vector<const Vehicle*>& list, SortKey key) {
        std::sort(list.begin(), list.end(), idAscending);
        switch (key) {
        case SortKey::PriceAscending:
            std::stable_sort(list.begin(), list.end(),
                [](const Vehicle* a, const Vehicle* b) { return a->price() < b->price(); });
            break;
        case SortKey::PriceDescending:
            std::stable_sort(list.begin(), list.end(),
                [](const Vehicle* a, const Vehicle* b) { return a->price() > b->price(); });
            break;
        case SortKey::Power:
            std::stable_sort(list.begin(), list.end(), [](const Vehicle* a, const Vehicle* b) {
                return a->horsepower() > b->horsepower();
                });
            break;
        case SortKey::Consumption:
            std::stable_sort(list.begin(), list.end(), [](const Vehicle* a, const Vehicle* b) {
                return a->consumption() < b->consumption();
                });
            break;
        case SortKey::Range:
            std::stable_sort(list.begin(), list.end(), [](const Vehicle* a, const Vehicle* b) {
                return a->rangeKm() > b->rangeKm();
                });
            break;
        case SortKey::Score:
            break;
        }
    }

    std::string readLine(const std::string& prompt) {
        std::cout << prompt << std::flush;
        std::string line;
        if (!std::getline(std::cin, line)) {
            throw InputClosed();
        }
        return trim(line);
    }

    void printError(const std::string& message) {
        std::cout << "  [Hata] " << message << "\n";
    }

    void printInfo(const std::string& message) {
        std::cout << "  [Bilgi] " << message << "\n";
    }

    int askInteger(const std::string& prompt, int minimum, int maximum) {
        while (true) {
            int value = 0;
            if (parseInteger(readLine(prompt), value) && value >= minimum && value <= maximum) {
                return value;
            }
            printError("Lütfen " + toText(minimum) + " ile " + toText(maximum) +
                " arasında bir tam sayı girin.");
        }
    }

    bool askOptionalInteger(const std::string& prompt, int minimum, int maximum, int& result) {
        while (true) {
            std::string text = readLine(prompt);
            if (text.empty()) {
                return false;
            }
            int value = 0;
            if (parseInteger(text, value) && value >= minimum && value <= maximum) {
                result = value;
                return true;
            }
            printError("Lütfen " + toText(minimum) + " ile " + toText(maximum) +
                " arasında bir tam sayı girin veya boş bırakın.");
        }
    }

    double askDecimal(const std::string& prompt, double minimum, double maximum) {
        while (true) {
            double value = 0;
            if (parseDecimal(readLine(prompt), value) && value >= minimum && value <= maximum) {
                return value;
            }
            printError("Lütfen " + formatTrimmed(minimum, 2) + " ile " + formatTrimmed(maximum, 2) +
                " arasında bir sayı girin.");
        }
    }

    bool askOptionalDecimal(const std::string& prompt, double minimum, double maximum,
        double& result) {
        while (true) {
            std::string text = readLine(prompt);
            if (text.empty()) {
                return false;
            }
            double value = 0;
            if (parseDecimal(text, value) && value >= minimum && value <= maximum) {
                result = value;
                return true;
            }
            printError("Lütfen " + formatTrimmed(minimum, 2) + " ile " + formatTrimmed(maximum, 2) +
                " arasında bir sayı girin veya boş bırakın.");
        }
    }

    std::string askText(const std::string& prompt) {
        while (true) {
            std::string text = readLine(prompt);
            if (text.empty()) {
                printError("Bu alan boş bırakılamaz.");
            }
            else if (text.find(',') != std::string::npos) {
                printError("Virgül kullanılamaz.");
            }
            else if (displayLength(text) > 30) {
                printError("En fazla 30 karakter girilebilir.");
            }
            else {
                return text;
            }
        }
    }

    bool askOptionalText(const std::string& prompt, std::string& result) {
        while (true) {
            std::string text = readLine(prompt);
            if (text.empty()) {
                return false;
            }
            if (text.find(',') != std::string::npos) {
                printError("Virgül kullanılamaz.");
            }
            else if (displayLength(text) > 30) {
                printError("En fazla 30 karakter girilebilir.");
            }
            else {
                result = text;
                return true;
            }
        }
    }

    bool askConfirmation(const std::string& prompt) {
        while (true) {
            std::string answer = toLowerAscii(readLine(prompt + " (e/h): "));
            if (answer == "e" || answer == "evet") {
                return true;
            }
            if (answer == "h" || answer == "hayir" || answer == "hayır") {
                return false;
            }
            printError("Lütfen 'e' (evet) veya 'h' (hayır) yazın.");
        }
    }

    void printTitle(const std::string& title) {
        std::string line(64, '=');
        std::cout << "\n" << line << "\n  " << title << "\n" << line << "\n";
    }

    void printVehicleTable(const std::vector<const Vehicle*>& vehicles,
        const std::vector<double>* scores) {
        const size_t widths[] = { 4, 6, 12, 14, 12, 5, 9, 15, 8, 11, 6 };
        const char* headers[] = { "ID", "Tip", "Marka", "Model", "Fiyat (TL)", "BG", "Yakıt",
                                 "Tüketim", "Menzil", "Ek Özellik", "Puan" };
        size_t columns = scores ? 11 : 10;
        size_t totalWidth = 0;
        std::ostringstream header;
        for (size_t c = 0; c < columns; ++c) {
            bool right = (c == 0 || c == 4 || c == 5 || c == 7 || c == 8 || c == 10);
            header << (c == 0 ? "" : " | ")
                << (right ? padLeft(headers[c], widths[c]) : padRight(headers[c], widths[c]));
            totalWidth += widths[c] + (c == 0 ? 0 : 3);
        }
        std::string separator(totalWidth, '-');
        std::cout << header.str() << "\n" << separator << "\n";
        for (size_t i = 0; i < vehicles.size(); ++i) {
            const Vehicle& v = *vehicles[i];
            std::string consumption = formatTrimmed(v.consumption(), 2) + " " + v.consumptionUnit();
            std::string range = v.isElectric() ? toText(v.rangeKm()) + " km" : "-";
            std::cout << padLeft(toText(v.id()), widths[0]) << " | "
                << padRight(v.typeName(), widths[1]) << " | "
                << padRight(v.brand(), widths[2]) << " | "
                << padRight(v.model(), widths[3]) << " | "
                << padLeft(formatPrice(v.price()), widths[4]) << " | "
                << padLeft(toText(v.horsepower()), widths[5]) << " | "
                << padRight(fuelName(v.fuel()), widths[6]) << " | "
                << padLeft(consumption, widths[7]) << " | "
                << padLeft(range, widths[8]) << " | "
                << padRight(v.extraSummary(), widths[9]);
            if (scores) {
                std::cout << " | " << padLeft(formatTrimmed((*scores)[i], 1), widths[10]);
            }
            std::cout << "\n";
        }
        std::cout << separator << "\n" << vehicles.size() << " kayıt listelendi.\n";
    }

    void printVehicleList(const std::vector<const Vehicle*>& vehicles) {
        printVehicleTable(vehicles, nullptr);
    }

    void saveRepository(const VehicleRepository& repository) {
        std::string error;
        if (repository.save(error)) {
            printInfo("Değişiklikler dosyaya kaydedildi.");
        }
        else {
            printError(error);
            printError("Değişiklik yalnızca bellekte kaldı; program kapanırsa kaybolur.");
        }
    }

    void printFuelMenu() {
        std::cout << "    1) Benzin   2) Dizel   3) Elektrik   4) Hibrit\n";
    }

    void printBodyMenu() {
        std::cout << "    1) Binek   2) SUV\n";
    }

    void addVehicle(VehicleRepository& repository) {
        printTitle("YENİ ARAÇ EKLE");
        std::cout << "  Araç tipi:\n";
        printBodyMenu();
        BodyType body = bodyFromMenuNumber(askInteger("  Seçiminiz: ", 1, 2));
        std::string brand = askText("  Marka: ");
        std::string model = askText("  Model: ");
        double price = askDecimal("  Fiyat (TL): ", 1, 1000000000.0);
        price = std::floor(price + 0.5);
        int horsepower = askInteger("  Beygir gücü (BG): ", 1, 2000);
        std::cout << "  Yakıt türü:\n";
        printFuelMenu();
        FuelType fuel = fuelFromMenuNumber(askInteger("  Seçiminiz: ", 1, 4));
        std::string unit = fuel == FuelType::Electric ? "kWh/100km" : "L/100km";
        double consumption = askDecimal("  Tüketim (" + unit + "): ", 0.1, 100.0);
        int rangeKm = 0;
        if (fuel == FuelType::Electric) {
            rangeKm = askInteger("  Menzil (km): ", 50, 2000);
        }
        std::unique_ptr<Vehicle> vehicle =
            createVehicle(body, repository.takeNextId(), brand, model, price, horsepower, fuel,
                consumption, rangeKm);
        while (true) {
            if (vehicle->applyExtra(readLine("  " + vehicle->extraPrompt() + ": "))) {
                break;
            }
            printError("Geçersiz değer, lütfen tekrar deneyin.");
        }
        std::string validation = validateVehicle(*vehicle);
        if (!validation.empty()) {
            printError(validation);
            return;
        }
        std::vector<const Vehicle*> preview(1, vehicle.get());
        std::cout << "\n";
        printVehicleList(preview);
        if (!askConfirmation("  Bu araç eklensin mi?")) {
            printInfo("Ekleme iptal edildi.");
            return;
        }
        int id = repository.add(std::move(vehicle));
        printInfo("Araç " + toText(id) + " numaralı ID ile eklendi.");
        saveRepository(repository);
    }

    void deleteVehicle(VehicleRepository& repository) {
        printTitle("ARAÇ SİL");
        if (repository.empty()) {
            printInfo("Envanter boş, silinecek araç yok.");
            return;
        }
        int id = askInteger("  Silinecek aracın ID'si: ", 1, INT_MAX);
        Vehicle* vehicle = repository.find(id);
        if (vehicle == nullptr) {
            printError(toText(id) + " numaralı araç bulunamadı.");
            return;
        }
        std::vector<const Vehicle*> preview(1, vehicle);
        printVehicleList(preview);
        if (!askConfirmation("  Bu araç kalıcı olarak silinsin mi?")) {
            printInfo("Silme iptal edildi.");
            return;
        }
        repository.remove(id);
        printInfo("Araç silindi.");
        saveRepository(repository);
    }

    void updateVehicle(VehicleRepository& repository) {
        printTitle("ARAÇ GÜNCELLE");
        if (repository.empty()) {
            printInfo("Envanter boş, güncellenecek araç yok.");
            return;
        }
        int id = askInteger("  Güncellenecek aracın ID'si: ", 1, INT_MAX);
        Vehicle* current = repository.find(id);
        if (current == nullptr) {
            printError(toText(id) + " numaralı araç bulunamadı.");
            return;
        }
        std::vector<const Vehicle*> preview(1, current);
        printVehicleList(preview);
        std::cout << "  Değiştirmek istemediğiniz alanları boş bırakın.\n";

        std::unique_ptr<Vehicle> draft(current->clone());
        bool wasElectric = draft->isElectric();

        std::string text;
        if (askOptionalText("  Marka [" + draft->brand() + "]: ", text)) {
            draft->setBrand(text);
        }
        if (askOptionalText("  Model [" + draft->model() + "]: ", text)) {
            draft->setModel(text);
        }
        double decimal = 0;
        if (askOptionalDecimal("  Fiyat (TL) [" + formatPrice(draft->price()) + "]: ", 1,
            1000000000.0, decimal)) {
            draft->setPrice(std::floor(decimal + 0.5));
        }
        int integer = 0;
        if (askOptionalInteger("  Beygir gücü [" + toText(draft->horsepower()) + "]: ", 1, 2000,
            integer)) {
            draft->setHorsepower(integer);
        }
        std::cout << "  Yakıt türü (şu an: " << fuelName(draft->fuel()) << "):\n";
        printFuelMenu();
        if (askOptionalInteger("  Yeni yakıt türü (boş = değiştirme): ", 1, 4, integer)) {
            draft->setFuel(fuelFromMenuNumber(integer));
        }
        bool unitChanged = wasElectric != draft->isElectric();
        std::string consumptionPrompt = "  Tüketim (" + draft->consumptionUnit() + ")";
        if (unitChanged) {
            draft->setConsumption(askDecimal(consumptionPrompt + " (yakıt türü değiştiği için zorunlu): ",
                0.1, 100.0));
        }
        else if (askOptionalDecimal(consumptionPrompt + " [" + formatTrimmed(draft->consumption(), 2) +
            "]: ",
            0.1, 100.0, decimal)) {
            draft->setConsumption(decimal);
        }
        if (draft->isElectric()) {
            if (draft->rangeKm() == 0) {
                draft->setRangeKm(askInteger("  Menzil (km) (elektrikli için zorunlu): ", 50, 2000));
            }
            else if (askOptionalInteger("  Menzil (km) [" + toText(draft->rangeKm()) + "]: ", 50,
                2000, integer)) {
                draft->setRangeKm(integer);
            }
        }
        else {
            draft->setRangeKm(0);
        }
        while (true) {
            std::string extra = readLine("  " + draft->extraPrompt() + " (boş = değiştirme): ");
            if (extra.empty() || draft->applyExtra(extra)) {
                break;
            }
            printError("Geçersiz değer, lütfen tekrar deneyin.");
        }
        std::string validation = validateVehicle(*draft);
        if (!validation.empty()) {
            printError(validation);
            printInfo("Güncelleme iptal edildi.");
            return;
        }
        std::vector<const Vehicle*> updatedPreview(1, draft.get());
        std::cout << "\n  Yeni hali:\n";
        printVehicleList(updatedPreview);
        if (!askConfirmation("  Değişiklikler kaydedilsin mi?")) {
            printInfo("Güncelleme iptal edildi.");
            return;
        }
        repository.replace(std::move(draft));
        printInfo("Araç güncellendi.");
        saveRepository(repository);
    }

    void searchVehicles(const VehicleRepository& repository) {
        printTitle("ARAÇ ARA");
        if (repository.empty()) {
            printInfo("Envanter boş.");
            return;
        }
        std::cout << "    1) ID ile ara\n    2) Marka veya model adı ile ara\n";
        int choice = askInteger("  Seçiminiz: ", 1, 2);
        std::vector<const Vehicle*> found;
        if (choice == 1) {
            int id = askInteger("  Aranacak ID: ", 1, INT_MAX);
            const Vehicle* vehicle = repository.find(id);
            if (vehicle != nullptr) {
                found.push_back(vehicle);
            }
        }
        else {
            std::string term;
            while (term.empty()) {
                term = toLowerAscii(readLine("  Aranacak metin: "));
                if (term.empty()) {
                    printError("Arama metni boş olamaz.");
                }
            }
            std::vector<const Vehicle*> all = repository.all();
            for (size_t i = 0; i < all.size(); ++i) {
                std::string name = toLowerAscii(all[i]->displayName());
                if (name.find(term) != std::string::npos) {
                    found.push_back(all[i]);
                }
            }
        }
        if (found.empty()) {
            printInfo("Aramanızla eşleşen araç bulunamadı.");
            return;
        }
        std::cout << "\n";
        printVehicleList(found);
    }

    void vehicleManagementMenu(VehicleRepository& repository) {
        while (true) {
            printTitle("ARAÇ YÖNETİMİ");
            std::cout << "  1) Tüm araçları listele\n"
                << "  2) Araç ekle\n"
                << "  3) Araç güncelle\n"
                << "  4) Araç sil\n"
                << "  5) Araç ara\n"
                << "  0) Ana menüye dön\n";
            int choice = askInteger("  Seçiminiz: ", 0, 5);
            if (choice == 0) {
                return;
            }
            if (choice == 1) {
                printTitle("TÜM ARAÇLAR");
                if (repository.empty()) {
                    printInfo("Envanter boş. Araç Yönetimi menüsünden araç ekleyebilirsiniz.");
                }
                else {
                    std::vector<const Vehicle*> all = repository.all();
                    std::sort(all.begin(), all.end(), idAscending);
                    printVehicleList(all);
                }
            }
            else if (choice == 2) {
                addVehicle(repository);
            }
            else if (choice == 3) {
                updateVehicle(repository);
            }
            else if (choice == 4) {
                deleteVehicle(repository);
            }
            else {
                searchVehicles(repository);
            }
        }
    }

    Preferences askPreferences() {
        Preferences prefs;
        std::cout << "  Yalnızca bütçe zorunludur; diğer sorular boş bırakılırsa dikkate alınmaz.\n";
        prefs.budget = askDecimal("  Maksimum bütçe (TL): ", 1, 1000000000.0);

        std::cout << "  Yakıt türü:\n";
        printFuelMenu();
        int number = 0;
        if (askOptionalInteger("  Tercih (boş = fark etmez): ", 1, 4, number)) {
            prefs.hasFuel = true;
            prefs.fuel = fuelFromMenuNumber(number);
        }
        std::cout << "  Araç tipi:\n";
        printBodyMenu();
        if (askOptionalInteger("  Tercih (boş = fark etmez): ", 1, 2, number)) {
            prefs.hasBody = true;
            prefs.body = bodyFromMenuNumber(number);
        }
        if (askOptionalInteger("  En az beygir gücü (boş = fark etmez): ", 1, 2000, number)) {
            prefs.hasMinHorsepower = true;
            prefs.minHorsepower = number;
        }
        bool electricPossible = !prefs.hasFuel || prefs.fuel == FuelType::Electric;
        bool fuelPossible = !prefs.hasFuel || prefs.fuel != FuelType::Electric;
        double decimal = 0;
        if (fuelPossible &&
            askOptionalDecimal("  En fazla yakıt tüketimi (L/100km, boş = fark etmez): ", 0.1, 100.0,
                decimal)) {
            prefs.hasMaxFuelConsumption = true;
            prefs.maxFuelConsumption = decimal;
        }
        if (electricPossible) {
            if (askOptionalDecimal("  En fazla elektrik tüketimi (kWh/100km, boş = fark etmez): ", 0.1,
                100.0, decimal)) {
                prefs.hasMaxElectricConsumption = true;
                prefs.maxElectricConsumption = decimal;
            }
            std::cout << "  Not: Menzil şartı girilirse yalnızca elektrikli araçlar değerlendirilir.\n";
            if (askOptionalInteger("  En az menzil (km, boş = fark etmez): ", 50, 2000, number)) {
                prefs.hasMinRange = true;
                prefs.minRange = number;
            }
        }
        return prefs;
    }

    void showTopRecommendations(const VehicleRepository& repository) {
        printTitle("ÖNERİ: UYGUNLUK PUANINA GÖRE İLK 3 ARAÇ");
        if (repository.empty()) {
            printInfo("Envanter boş; öneri yapılamıyor.");
            return;
        }
        Preferences prefs = askPreferences();
        std::vector<const Vehicle*> candidates = filterVehicles(repository.all(), prefs);
        if (candidates.empty()) {
            printInfo("Bu kriterlere uyan araç bulunamadı. Bütçeyi artırmayı veya şartları gevşetmeyi deneyin.");
            return;
        }
        std::vector<ScoredVehicle> scored = scoreVehicles(candidates, prefs);
        size_t count = (std::min<size_t>)(3, scored.size());
        std::cout << "\n  Kriterlere uyan " << candidates.size() << " araç arasından en uygun "
            << count << " araç:\n\n";
        for (size_t i = 0; i < count; ++i) {
            const ScoredVehicle& entry = scored[i];
            std::cout << "  " << (i + 1) << ". " << entry.vehicle->displayName() << "  (ID "
                << entry.vehicle->id() << ")  -  Uygunluk puanı: "
                << formatTrimmed(entry.score, 1) << " / 100\n";
            std::cout << "     " << entry.vehicle->typeName() << ", " << fuelName(entry.vehicle->fuel())
                << ", " << formatPrice(entry.vehicle->price()) << " TL, "
                << entry.vehicle->horsepower() << " BG\n";
            std::cout << "     Neden seçildi:\n";
            for (size_t r = 0; r < entry.reasons.size(); ++r) {
                std::cout << "       - " << entry.reasons[r] << "\n";
            }
            std::cout << "\n";
        }
    }

    void showFilteredVehicles(const VehicleRepository& repository) {
        printTitle("FİLTRELEME");
        if (repository.empty()) {
            printInfo("Envanter boş.");
            return;
        }
        Preferences prefs = askPreferences();
        std::vector<const Vehicle*> candidates = filterVehicles(repository.all(), prefs);
        if (candidates.empty()) {
            printInfo("Bu kriterlere uyan araç bulunamadı.");
            return;
        }
        std::cout << "\n";
        printVehicleList(candidates);
    }

    void decisionSupportMenu(const VehicleRepository& repository) {
        while (true) {
            printTitle("KARAR DESTEK");
            std::cout << "  1) Kriterlere göre filtrele\n"
                << "  2) Bana en uygun 3 aracı öner\n"
                << "  0) Ana menüye dön\n";
            int choice = askInteger("  Seçiminiz: ", 0, 2);
            if (choice == 0) {
                return;
            }
            if (choice == 1) {
                showFilteredVehicles(repository);
            }
            else {
                showTopRecommendations(repository);
            }
        }
    }

    void sortingMenu(const VehicleRepository& repository) {
        while (true) {
            printTitle("SIRALAMA");
            std::cout << "  1) Fiyata göre (artan)\n"
                << "  2) Fiyata göre (azalan)\n"
                << "  3) Beygir gücüne göre (çoktan aza)\n"
                << "  4) Tüketime göre (azdan çoğa, yalnızca L/100km kullanan araçlar)\n"
                << "  5) Menzile göre (çoktan aza, yalnızca elektrikli araçlar)\n"
                << "  6) Uygunluk puanına göre (tercih girişi gerekir)\n"
                << "  0) Ana menüye dön\n";
            int choice = askInteger("  Seçiminiz: ", 0, 6);
            if (choice == 0) {
                return;
            }
            if (repository.empty()) {
                printInfo("Envanter boş; sıralanacak araç yok.");
                continue;
            }
            std::vector<const Vehicle*> list = repository.all();
            if (choice == 6) {
                Preferences prefs = askPreferences();
                std::vector<const Vehicle*> candidates = filterVehicles(list, prefs);
                if (candidates.empty()) {
                    printInfo("Bu kriterlere uyan araç bulunamadı.");
                    continue;
                }
                std::vector<ScoredVehicle> scored = scoreVehicles(candidates, prefs);
                std::vector<const Vehicle*> ordered;
                std::vector<double> scores;
                for (size_t i = 0; i < scored.size(); ++i) {
                    ordered.push_back(scored[i].vehicle);
                    scores.push_back(scored[i].score);
                }
                std::cout << "\n";
                printVehicleTable(ordered, &scores);
                continue;
            }
            SortKey key = SortKey::PriceAscending;
            if (choice == 2) {
                key = SortKey::PriceDescending;
            }
            else if (choice == 3) {
                key = SortKey::Power;
            }
            else if (choice == 4) {
                key = SortKey::Consumption;
                std::vector<const Vehicle*> filtered;
                for (size_t i = 0; i < list.size(); ++i) {
                    if (!list[i]->isElectric()) {
                        filtered.push_back(list[i]);
                    }
                }
                list = filtered;
            }
            else if (choice == 5) {
                key = SortKey::Range;
                std::vector<const Vehicle*> filtered;
                for (size_t i = 0; i < list.size(); ++i) {
                    if (list[i]->isElectric()) {
                        filtered.push_back(list[i]);
                    }
                }
                list = filtered;
            }
            if (list.empty()) {
                printInfo("Bu sıralama için uygun araç bulunmuyor.");
                continue;
            }
            sortVehicles(list, key);
            std::cout << "\n";
            printVehicleList(list);
        }
    }

    void showStatistics(const VehicleRepository& repository) {
        printTitle("İSTATİSTİKLER");
        if (repository.empty()) {
            printInfo("Envanter boş; istatistik üretilemiyor.");
            return;
        }
        std::vector<const Vehicle*> all = repository.all();
        std::map<std::string, int> typeCounts;
        std::map<std::string, int> fuelCounts;
        double priceTotal = 0;
        double horsepowerTotal = 0;
        double rangeTotal = 0;
        int electricCount = 0;
        const Vehicle* cheapest = all[0];
        const Vehicle* strongest = all[0];
        for (size_t i = 0; i < all.size(); ++i) {
            const Vehicle& v = *all[i];
            typeCounts[v.typeName()]++;
            fuelCounts[fuelName(v.fuel())]++;
            priceTotal += v.price();
            horsepowerTotal += v.horsepower();
            if (v.isElectric()) {
                rangeTotal += v.rangeKm();
                ++electricCount;
            }
            if (v.price() < cheapest->price()) {
                cheapest = &v;
            }
            if (v.horsepower() > strongest->horsepower()) {
                strongest = &v;
            }
        }
        double count = static_cast<double>(all.size());
        std::cout << "  Toplam araç sayısı        : " << all.size() << "\n\n";
        std::cout << "  Araç türlerine göre dağılım:\n";
        for (std::map<std::string, int>::const_iterator it = typeCounts.begin();
            it != typeCounts.end(); ++it) {
            std::cout << "    " << padRight(it->first, 10) << ": " << it->second << " (%"
                << formatTrimmed(it->second * 100.0 / count, 1) << ")\n";
        }
        std::cout << "\n  Yakıt türlerine göre dağılım:\n";
        for (std::map<std::string, int>::const_iterator it = fuelCounts.begin();
            it != fuelCounts.end(); ++it) {
            std::cout << "    " << padRight(it->first, 10) << ": " << it->second << " (%"
                << formatTrimmed(it->second * 100.0 / count, 1) << ")\n";
        }
        std::cout << "\n  Ortalama fiyat            : " << formatPrice(priceTotal / count) << " TL\n";
        std::cout << "  Ortalama beygir gücü      : " << formatTrimmed(horsepowerTotal / count, 1)
            << " BG\n";
        std::cout << "  En uygun fiyatlı araç     : " << cheapest->displayName() << " (ID "
            << cheapest->id() << ", " << formatPrice(cheapest->price()) << " TL)\n";
        std::cout << "  En yüksek beygir gücü     : " << strongest->displayName() << " (ID "
            << strongest->id() << ", " << strongest->horsepower() << " BG)\n";
        if (electricCount > 0) {
            std::cout << "  Ortalama elektrikli menzil: " << formatTrimmed(rangeTotal / electricCount, 1)
                << " km (" << electricCount << " elektrikli araç)\n";
        }
        else {
            std::cout << "  Ortalama elektrikli menzil: Envanterde elektrikli araç yok\n";
        }
    }

    void mainMenu(VehicleRepository& repository) {
        while (true) {
            printTitle("ARAÇ KARAR DESTEK SİSTEMİ");
            std::cout << "  Kayıtlı araç sayısı: " << repository.size() << "\n\n"
                << "  1) Araç Yönetimi\n"
                << "  2) Karar Destek (filtreleme ve öneri)\n"
                << "  3) Sıralama\n"
                << "  4) İstatistikler\n"
                << "  0) Çıkış\n";
            int choice = askInteger("  Seçiminiz: ", 0, 4);
            if (choice == 0) {
                if (askConfirmation("  Programdan çıkmak istiyor musunuz?")) {
                    std::cout << "\n  Görüşmek üzere!\n";
                    return;
                }
            }
            else if (choice == 1) {
                vehicleManagementMenu(repository);
            }
            else if (choice == 2) {
                decisionSupportMenu(repository);
            }
            else if (choice == 3) {
                sortingMenu(repository);
            }
            else {
                showStatistics(repository);
            }
        }
    }

}

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
#endif
    std::string path = argc > 1 ? argv[1] : "data/araclar.csv";
    VehicleRepository repository(path);
    std::string report;
    repository.load(report);
    std::cout << "\n  " << report << "\n";
    try {
        mainMenu(repository);
    }
    catch (const InputClosed&) {
        std::cout << "\n\n  Girdi akışı kapandı; program güvenli şekilde sonlandırılıyor.\n";
    }
    return 0;
}
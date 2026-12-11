#include "timeline.hpp"
#include "streaming_item.hpp"
#include "playlist_forecast.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <iomanip>
#include <sstream>
#include <set>
#include <tuple>
#include <utility>

namespace catarina {

namespace {
using BlockClock = std::pair<std::string, int>;
BlockClock clockOf(const Block& b) { return {b.date, b.minuteOfDay}; }

std::string asciiFold(std::string value){
    for(char& c:value)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}
std::string removeAudioExtension(std::string name){
    const auto p=name.find_last_of("/\\");
    if(p!=std::string::npos)name=name.substr(p+1);
    const auto dot=name.find_last_of('.');
    if(dot!=std::string::npos){
        const auto ext=asciiFold(name.substr(dot));
        if(ext==".mp3" || ext==".wav" || ext==".flac" || ext==".ogg" || ext==".m4a")name.resize(dot);
    }
    if(name.size()>=2 && name.front()=='[' && name.back()==']')
        name=name.substr(1,name.size()-2);
    return asciiFold(name);
}

// Reconciliacao por tres fotografias: TXT anterior (baseline), estado local
// da Playlist, novo TXT. A marca persistida de "manual" NAO e prova de
// edicao: em migracoes antigas ela podia ser aplicada a todos os blocos.
// Cada mudanca e avaliada comparando os conteudos, nao o flag legado.
struct SourceAlignment {
    std::vector<int> baseToCurrent;
    std::vector<std::vector<std::size_t>> insertedAtGap;
};
// Os nomes que permanecem iguais sao as ancoras da edicao. A posicao
// numerica do arquivo TXT muda quando uma vinheta e apagada; usar um
// algoritmo de distancia de edicao que favorece "substituicao" provoca
// falsos conflitos nas musicas seguintes. O LCS preserva as ancoras.
std::optional<SourceAlignment> alignToBaseline(const std::vector<std::string>& base,
                                               const std::vector<Item>& current) {
    const std::size_t n=base.size(),m=current.size();
    if(n>500 || m>500)return std::nullopt;
    std::vector<std::string> sig;
    sig.reserve(m);
    for(const auto& item:current)sig.push_back(Timeline::sourceSignature(item));
    const std::size_t width=m+1;
    std::vector<int> lcs((n+1)*width,0);
    auto d=[&](std::size_t i,std::size_t j)->int&{return lcs[i*width+j];};
    for(std::size_t ii=n;ii-->0;)for(std::size_t jj=m;jj-->0;){
        if(base[ii]==sig[jj])d(ii,jj)=1+d(ii+1,jj+1);
        else d(ii,jj)=std::max(d(ii+1,jj),d(ii,jj+1));
    }
    std::vector<std::pair<std::size_t,std::size_t>> anchors;
    std::size_t i=0,j=0;
    while(i<n && j<m){
        if(base[i]==sig[j] && d(i,j)==1+d(i+1,j+1)){
            anchors.emplace_back(i,j);++i;++j;
        }else if(d(i+1,j)>=d(i,j+1))++i;
        else ++j;
    }
    SourceAlignment result;
    result.baseToCurrent.assign(n,-1);
    result.insertedAtGap.resize(n+1);
    std::size_t bi=0,cj=0;
    for(std::size_t a=0;a<=anchors.size();++a){
        const std::size_t nextB=a<anchors.size()?anchors[a].first:n;
        const std::size_t nextC=a<anchors.size()?anchors[a].second:m;
        const auto baseRun=nextB-bi,sideRun=nextC-cj;
        if(baseRun==sideRun){
            // Mesmo numero de slots entre ancoras: substituicoes locais.
            for(std::size_t k=0;k<baseRun;++k)
                result.baseToCurrent[bi+k]=static_cast<int>(cj+k);
        }else{
            // Remocao/insercao alterou a quantidade de slots. Nao inventar
            // pares posicionais: as faixas diferentes sao uma unica regiao
            // editada e as faixas seguintes continuam ancoradas pelo LCS.
            for(std::size_t k=cj;k<nextC;++k)
                result.insertedAtGap[nextB].push_back(k);
        }
        if(a<anchors.size()){
            result.baseToCurrent[nextB]=static_cast<int>(nextC);
            bi=nextB+1;cj=nextC+1;
        }
    }
    return result;
}

struct ThreeWayResult {
    std::vector<Item> items;
    std::size_t concurrent=0;
    std::size_t newTxtItems=0;
};
std::optional<ThreeWayResult> mergeSourceAndOperator(
    const std::vector<std::string>& baseline,
    const std::vector<Item>& local,
    const std::vector<Item>& remote) {
    // A GRADE diaria identifica o slot por horario + posicao. Quando a
    // quantidade de itens nao mudou, o pareamento POR POSICAO e inequívoco.
    // Nao usar distancia de edicao neste caso: VHTs repetidas fazem o LCS
    // vincular a primeira vinheta a uma ocorrencia posterior e causam uma
    // mesclagem fantasma (audio velho + novo embora so o TXT tenha mudado).
    if(baseline.size()==local.size() && baseline.size()==remote.size()) {
        ThreeWayResult out;
        out.items.reserve(local.size()+remote.size());
        std::set<std::string> ids;
        for(std::size_t i=0;i<baseline.size();++i){
            const auto ls=Timeline::sourceSignature(local[i]);
            const auto rs=Timeline::sourceSignature(remote[i]);
            const bool localChanged=ls!=baseline[i];
            const bool txtChanged=rs!=baseline[i];
            auto pushUnique=[&](Item v){
                if(!ids.insert(v.id).second){
                    const auto root=v.id+"~txt-"+Timeline::sourceSignature(v);
                    v.id=root;
                    for(unsigned n=2;!ids.insert(v.id).second;++n)
                        v.id=root+"-"+std::to_string(n);
                }
                out.items.push_back(std::move(v));
            };
            if(!localChanged && txtChanged){
                pushUnique(remote[i]); // substituicao de slot, nao insercao aditiva
            }else if(localChanged && !txtChanged){
                pushUnique(local[i]);
            }else if(localChanged && txtChanged && ls!=rs){
                pushUnique(local[i]);pushUnique(remote[i]);
                ++out.concurrent;++out.newTxtItems;
            }else{
                // Nem o TXT nem o operador mudou; conservar o ID e a duracao.
                pushUnique(localChanged?remote[i]:local[i]);
            }
        }
        return out;
    }
    const auto equalToBaseline=[&](const std::vector<Item>& side){
        if(side.size()!=baseline.size())return false;
        for(std::size_t i=0;i<side.size();++i)
            if(Timeline::sourceSignature(side[i])!=baseline[i])return false;
        return true;
    };
    if(equalToBaseline(local)) {
        // Exclusoes e substituicoes SOMENTE no TXT sao a nova sequencia,
        // nunca uma mesclagem. Inclusive quando o TXT remove uma vinheta.
        ThreeWayResult out;out.items=remote;
        return out;
    }
    if(equalToBaseline(remote)){
        ThreeWayResult out;out.items=local;
        return out;
    }
    const auto l=alignToBaseline(baseline,local);
    const auto r=alignToBaseline(baseline,remote);
    if(!l || !r)return std::nullopt;
    ThreeWayResult out;
    out.items.reserve(local.size()+remote.size());
    const auto signature=[](const Item& x){return Timeline::sourceSignature(x);};
    for(std::size_t i=0;i<=baseline.size();++i){
        // Insercoes genuinas (sem slot no TXT anterior) de ambos os lados.
        for(const auto index:l->insertedAtGap[i])out.items.push_back(local[index]);
        for(const auto index:r->insertedAtGap[i]){
            const Item& fresh=remote[index];
            // O mesmo UID e assinatura pode representar a MESMA insercao;
            // nunca deduplicar repeticoes intencionais com UIDs distintos.
            const bool same=std::any_of(l->insertedAtGap[i].begin(),l->insertedAtGap[i].end(),
                [&](std::size_t k){return local[k].id==fresh.id && signature(local[k])==signature(fresh);});
            if(!same){out.items.push_back(fresh);++out.newTxtItems;}
        }
        if(i==baseline.size())break;
        const int li=l->baseToCurrent[i],ri=r->baseToCurrent[i];
        const bool localSame=li>=0 && signature(local[li])==baseline[i];
        const bool remoteSame=ri>=0 && signature(remote[ri])==baseline[i];
        if(localSame) { // Playlist NAO mudou esse slot: TXT decide substituir/excluir.
            if(ri>=0){
                out.items.push_back(remoteSame?local[li]:remote[ri]);
                if(!remoteSame)++out.newTxtItems;
            }
        }else if(remoteSame) { // TXT NAO mudou o slot: preservar edicao local.
            if(li>=0)out.items.push_back(local[li]);
        }else { // Ambos mudaram a MESMA posicao (incluindo remocoes).
            if(li>=0)out.items.push_back(local[li]);
            if(ri>=0 && (li<0 || signature(local[li])!=signature(remote[ri]))) {
                out.items.push_back(remote[ri]);
                ++out.newTxtItems;
                if(li>=0)++out.concurrent;
            }
        }
    }
    // Quando uma fonte substitui na mesma posicao, ambos podiam reutilizar
    // bloco#indice. Reatribuir somente o UID duplicado, sem alterar audio.
    std::set<std::string> ids;
    for(auto& item:out.items){
        if(ids.insert(item.id).second)continue;
        const auto original=item.id+"~txt-"+signature(item);
        item.id=original;
        for(unsigned n=2;!ids.insert(item.id).second;++n)
            item.id=original+"-"+std::to_string(n);
    }
    return out;
}
}

bool Timeline::validDate(const std::string& date) {
    if (date.size() != 10 || date[4] != '-' || date[7] != '-') return false;
    for (std::size_t i = 0; i < date.size(); ++i) {
        if (i == 4 || i == 7) continue;
        if (!std::isdigit(static_cast<unsigned char>(date[i]))) return false;
    }
    const int year = std::stoi(date.substr(0, 4));
    const int month = std::stoi(date.substr(5, 2));
    const int day = std::stoi(date.substr(8, 2));
    if (year < 2000 || year > 2199 || month < 1 || month > 12 || day < 1) return false;
    constexpr int monthDays[] = {0,31,28,31,30,31,30,31,31,30,31,30,31};
    const bool leap = (year % 4 == 0) && (year % 100 != 0 || year % 400 == 0);
    return day <= monthDays[month] + ((month == 2 && leap) ? 1 : 0);
}

bool Timeline::validItem(const Item& item) {
    return !item.id.empty() && item.durationSeconds >= 0 &&
           item.type >= ItemType::Music && item.type <= ItemType::Track;
}

bool Timeline::beforeOrEqual(Pos a, Pos b) noexcept {
    return a.block < b.block || (a.block == b.block && a.item <= b.item);
}

std::optional<std::size_t> Timeline::blockPosition(const std::string& id) const {
    if (id.empty()) return std::nullopt;
    for (std::size_t bi = 0; bi < blocks_.size(); ++bi)
        if (blocks_[bi].id == id) return bi;
    return std::nullopt;
}

std::optional<Timeline::Pos> Timeline::itemPosition(const std::string& id) const {
    if (id.empty()) return std::nullopt;
    if(currentId_ && id==*currentId_ && currentPosition_){
        const auto p=*currentPosition_;
        if(p.block<blocks_.size() && p.item<blocks_[p.block].items.size() &&
           blocks_[p.block].items[p.item].id==id)return p;
    }
    for (std::size_t bi = 0; bi < blocks_.size(); ++bi)
        for (std::size_t ii = 0; ii < blocks_[bi].items.size(); ++ii)
            if (blocks_[bi].items[ii].id == id) return Pos{bi, ii};
    return std::nullopt;
}

std::optional<Timeline::Pos> Timeline::nextPosition(std::size_t block, std::size_t item) const {
    for (std::size_t bi = block; bi < blocks_.size(); ++bi) {
        const std::size_t start = bi == block ? item : 0;
        if (start < blocks_[bi].items.size()) return Pos{bi, start};
    }
    return std::nullopt;
}

bool Timeline::isProtected(Pos position) const {
    if (!currentId_) return false;
    const auto currentPos = itemPosition(*currentId_);
    return !currentPos || beforeOrEqual(position, *currentPos);
}

bool Timeline::queuedOrderValid(const std::vector<Block>& staged,
                                 const std::vector<std::string>& ids) const {
    if(ids.empty())return true;
    if(!currentId_)return false;
    const auto first=std::find(ids.begin(),ids.end(),*currentId_);
    if(first==ids.end())return false;
    std::size_t expected=static_cast<std::size_t>(first-ids.begin());
    bool reachedCurrent=false;
    for(const auto& block:staged)for(const auto& item:block.items){
        if(!reachedCurrent){if(item.id!=*currentId_)continue; reachedCurrent=true;}
        if(expected==ids.size())return true;
        if(item.id!=ids[expected])return false;
        ++expected;
    }
    return reachedCurrent && expected==ids.size();
}

bool Timeline::protectQueuedIds(const std::vector<std::string>& ids){
    if(ids.empty() || !queuedOrderValid(blocks_,ids))return false;
    queuedIds_=ids;
    return true;
}

bool Timeline::commit(std::vector<Block>&& staged) {
    // R15: itens FUTUROS nunca sao cadeados da grade, mesmo pre-carregados.
    // As edicoes publicas impedem mexer no NO AR e no historico (isProtected).
    // Se mudou a sequencia que estava preparada, desautorizar o snapshot
    // anterior; o AirMixSession reconcilia apenas decks que NAO iniciaram.
    if(!queuedOrderValid(staged,queuedIds_)){
        if(currentId_){
            bool found=false;
            for(const auto& block:staged)for(const auto& item:block.items)
                if(item.id==*currentId_)found=true;
            if(!found)return false; // nunca perder a ancora real NO AR
        }
        queuedIds_.clear();
    }
    auto nextToken=std::make_shared<const int>(0);
    blocks_.swap(staged);
    contentToken_=std::move(nextToken);mediaToken_=contentToken_;
    currentPosition_=currentId_?itemPosition(*currentId_):std::nullopt;
    ++revision_;
    return true;
}

bool Timeline::commitLocalItems(std::size_t block, std::vector<Item>&& items,
                                std::optional<std::size_t> secondBlock,
                                std::vector<Item>&& secondItems,bool orderOnly) {
    // Allocate before publication; only affected vectors are staged.
    const auto cur=currentId_?itemPosition(*currentId_):std::nullopt;
    if(currentId_ && !cur)return false;
    if(cur && (cur->block==block || (secondBlock && cur->block==*secondBlock))){
        const auto& edited=cur->block==block?items:secondItems;
        if(cur->item>=edited.size() || edited[cur->item].id!=*currentId_)return false;
    }
    auto nextToken=std::make_shared<const int>(0);
    blocks_[block].items.swap(items);
    if(secondBlock)blocks_[*secondBlock].items.swap(secondItems);
    if(!queuedOrderValid(blocks_,queuedIds_))queuedIds_.clear();
    contentToken_=std::move(nextToken);
    if(!orderOnly)mediaToken_=contentToken_;
    currentPosition_=cur;
    ++revision_;
    return true;
}

bool Timeline::restoreUnstartedBlock(const Block& source, const std::string& today,
                                     std::string& error) {
    error.clear();
    if(!validDate(today) || !validDate(source.date) || source.date<today){
        error="Data invalida ou anterior ao dia de hoje";return false;
    }
    const auto pos=blockPosition(source.id);
    if(!pos){error="ID do bloco nao foi encontrado na Playlist";return false;}
    const auto& old=blocks_[*pos];
    if(old.date!=source.date || old.minuteOfDay!=source.minuteOfDay ||
       old.type!=source.type){
        error="ID da fonte nao corresponde ao mesmo bloco/hora/tipo";return false;
    }
    if(currentId_){
        const auto active=itemPosition(*currentId_);
        if(!active || *pos<=active->block){
            error="Bloco NO AR ou historico: restauracao proibida";return false;
        }
    }
    std::set<std::string> ids;
    for(const auto& b:blocks_)if(b.id!=source.id)
        for(const auto& item:b.items)ids.insert(item.id);
    for(const auto& item:source.items){
        if(!validItem(item) || !ids.insert(item.id).second){
            error="Identidade de item invalida ou duplicada";return false;
        }
    }
    auto staged=blocks_;
    auto replacement=source.items;
    // Apenas mesma identidade real conserva duracao ja medida no Windows.
    for(auto& item:replacement)for(const auto& prior:old.items){
        if(item.id==prior.id && sourceSignature(item)==sourceSignature(prior)){
            item.durationSeconds=prior.durationSeconds;
            break;
        }
    }
    staged[*pos].items=std::move(replacement);
    // Mesmo bloco: restauracao atual nao altera horario fixo registrado.
    return commit(std::move(staged));
}

bool Timeline::loadEmptySnapshot(std::vector<Block> blocks) {
    if (!blocks_.empty() || currentId_ || !queuedIds_.empty() || exhausted_) return false;
    std::set<std::string> blockIds, itemIds;
    for (const auto& block : blocks) {
        if (block.id.empty() || !blockIds.insert(block.id).second || !validDate(block.date) ||
            block.minuteOfDay < 0 || block.minuteOfDay >= 1440 ||
            (block.type != BlockType::Musical && block.type != BlockType::Commercial)) return false;
        for (const auto& item : block.items)
            if (!validItem(item) || !itemIds.insert(item.id).second) return false;
    }
    // Equivalente a addBlock/upper_bound: preserva ordem relativa em horarios iguais.
    std::stable_sort(blocks.begin(), blocks.end(), [](const Block& a,const Block& b){
        return clockOf(a)<clockOf(b);
    });
    return commit(std::move(blocks));
}

bool Timeline::addBlock(Block block) {
    if (block.id.empty() || blockPosition(block.id) || !validDate(block.date) ||
        block.minuteOfDay < 0 || block.minuteOfDay >= 1440 ||
        (block.type != BlockType::Musical && block.type != BlockType::Commercial)) return false;
    std::set<std::string> ids;
    for (const auto& item : block.items)
        if (!validItem(item) || !ids.insert(item.id).second || itemPosition(item.id)) return false;
    auto staged = blocks_;
    const auto place = std::upper_bound(staged.begin(), staged.end(), clockOf(block),
        [](const BlockClock& k, const Block& other){ return k < clockOf(other); });
    const std::size_t dest = static_cast<std::size_t>(place - staged.begin());
    if (currentId_) {
        const auto currentPos = itemPosition(*currentId_);
        if (!currentPos || dest <= currentPos->block) return false;
    }
    staged.insert(place, std::move(block));
    return commit(std::move(staged));
}

bool Timeline::insertItem(const std::string& blockId, Item item,
                          const std::string& anchorId, InsertSide side) {
    const auto block = blockPosition(blockId);
    if (!block || !validItem(item) || itemPosition(item.id)) return false;
    std::size_t index = blocks_[*block].items.size();
    if (!anchorId.empty()) {
        const auto anchor = itemPosition(anchorId);
        if (!anchor || anchor->block != *block) return false;
        index = anchor->item + (side == InsertSide::After ? 1U : 0U);
    }
    if (isProtected({*block, index})) return false;
    auto items = blocks_[*block].items;
    items.insert(items.begin() + static_cast<std::ptrdiff_t>(index), std::move(item));
    return commitLocalItems(*block,std::move(items));
}

std::string Timeline::deletionSuccessor(const std::string& id) const {
    const auto pos=itemPosition(id);
    if(!pos || isProtected(*pos))return {};
    const auto next=nextPosition(pos->block,pos->item+1);
    if(!next || isProtected(*next))return {};
    return blocks_[next->block].items[next->item].id;
}

bool Timeline::deleteItem(const std::string& id) {
    const auto position = itemPosition(id);
    if (!position || isProtected(*position)) return false;
    auto items = blocks_[position->block].items;
    items.erase(items.begin() + static_cast<std::ptrdiff_t>(position->item));
    return commitLocalItems(position->block,std::move(items));
}

Timeline::DeleteResult Timeline::deleteItemAndPublish(const std::string& id,const std::function<bool()>& publish) {
    const auto pos=itemPosition(id);
    if(!pos||isProtected(*pos)||!publish)return DeleteResult::Rejected;
    auto edited=blocks_[pos->block].items;
    edited.erase(edited.begin()+static_cast<std::ptrdiff_t>(pos->item));
    auto queuedBefore=queuedIds_;
    const auto tokenBefore=contentToken_,mediaBefore=mediaToken_;
    const auto revisionBefore=revision_;
    const auto cursorBefore=currentPosition_;
    // commitLocalItems swaps, so edited now contains the ORIGINAL vector.
    if(!commitLocalItems(pos->block,std::move(edited)))return DeleteResult::Rejected;
    const auto undo=[&]{
        blocks_[pos->block].items.swap(edited);
        queuedIds_.swap(queuedBefore);
        contentToken_=tokenBefore;mediaToken_=mediaBefore;revision_=revisionBefore;currentPosition_=cursorBefore;
    };
    try{if(publish())return DeleteResult::Published;}
    catch(...){undo();throw;}
    undo();return DeleteResult::PublishFailed;
}

bool Timeline::clearBlock(const std::string& blockId) {
    const auto bi = blockPosition(blockId);
    if (!bi) return false;
    if (currentId_) {
        const auto currentPos = itemPosition(*currentId_);
        if (!currentPos || *bi <= currentPos->block) return false;
    }
    if (blocks_[*bi].items.empty()) return true; // no-op; preserva ID, rotulo e posicao
    return commitLocalItems(*bi,{});
}

bool Timeline::moveItem(const std::string& id, const std::string& destinationBlockId,
                        const std::string& anchorId, InsertSide side) {
    const auto source = itemPosition(id);
    const auto dest = blockPosition(destinationBlockId);
    if (!source || !dest || isProtected(*source) || (!anchorId.empty() && anchorId == id)) return false;
    const auto& destItems=blocks_[*dest].items;
    std::size_t destIndex=destItems.size();
    if(!anchorId.empty()){
        const auto anchor=std::find_if(destItems.begin(),destItems.end(),[&](const Item& item){return item.id==anchorId;});
        if(anchor==destItems.end())return false;
        destIndex=static_cast<std::size_t>(anchor-destItems.begin())+(side==InsertSide::After?1U:0U);
    }
    if(*dest==source->block && destIndex>source->item)--destIndex;
    if(isProtected({*dest,destIndex}))return false;
    if(*dest==source->block && destIndex==source->item)return true;
    auto origin=blocks_[source->block].items;
    Item moving=std::move(origin[source->item]);
    origin.erase(origin.begin()+static_cast<std::ptrdiff_t>(source->item));
    if(*dest==source->block){
        origin.insert(origin.begin()+static_cast<std::ptrdiff_t>(destIndex),std::move(moving));
        return commitLocalItems(source->block,std::move(origin),std::nullopt,{},true);
    }
    auto target=destItems;
    target.insert(target.begin()+static_cast<std::ptrdiff_t>(destIndex),std::move(moving));
    return commitLocalItems(source->block,std::move(origin),*dest,std::move(target),true);
}

bool Timeline::publishFutureTtsPath(const std::string& id,const std::string& previousPath,
                                    const std::string& newPath,int seconds) {
    const auto pos=itemPosition(id);
    if(!pos||isProtected(*pos)||newPath.empty()||seconds<0)return false;
    const auto& old=blocks_[pos->block].items[pos->item];
    if(old.type!=ItemType::Tts||old.path!=previousPath)return false;
    auto items=blocks_[pos->block].items;
    items[pos->item].path=newPath;
    items[pos->item].durationSeconds=seconds;
    return commitLocalItems(pos->block,std::move(items));
}

bool Timeline::updateItemDuration(const std::string& id, int seconds) {
    if (seconds <= 0) return false;
    const auto pos = itemPosition(id);
    if (!pos) return false;
    if (blocks_[pos->block].items[pos->item].durationSeconds == seconds) return true;
    auto items=blocks_[pos->block].items;
    items[pos->item].durationSeconds=seconds;
    return commitLocalItems(pos->block,std::move(items));
}

std::string Timeline::normalizedMediaPath(std::string path) {
    std::replace(path.begin(),path.end(),'\\','/');
#ifdef _WIN32
    for(auto& c:path)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
#endif
    return path;
}
std::size_t Timeline::repairStoppedVinhetas(const VinhetaAliases& aliases, const std::string& today,
    int minuteOfDay, const std::set<std::string>& sealed, SourceBaselines& baselines) {
    if(hasStarted() || exhausted_ || !validDate(today) || minuteOfDay<0 || minuteOfDay>=1440 || aliases.empty())return 0;
    auto start=startBlockForTime(today,minuteOfDay);
    auto staged=blocks_;
    auto nextBaselines=baselines;
    std::size_t count=0;
    bool reached=false;
    for(auto& b:staged){
        if(b.date<today)continue;
        if(start && b.id==*start)reached=true;
        if(b.date==today && !reached)continue;
        const bool eligible=(b.type==BlockType::Musical && b.id.starts_with("GRADE|")) ||
                            (b.type==BlockType::Commercial && b.id.starts_with("MAPA|"));
        if(sealed.contains(b.id) || !eligible)continue;
        for(auto& i:b.items){
            if(i.type!=ItemType::Vinheta || i.path.empty())continue;
            const auto found=aliases.find({i.code,normalizedMediaPath(i.path)});
            if(found==aliases.end())continue;
            const auto before=sourceSignature(i);
            i.code=found->second.first;i.path=found->second.second;
            const auto after=sourceSignature(i);
            auto base=nextBaselines.find(b.id);
            if(base!=nextBaselines.end())for(auto& sig:base->second)if(sig==before)sig=after;
            ++count;
        }
    }
    if(!count || !commit(std::move(staged)))return 0;
    baselines=std::move(nextBaselines);return count;
}

std::string Timeline::sourceSignature(const Item& item) {
    // Assinatura estavel da identidade do audio, sem incluir UID (que depende
    // da posicao) nem duracao medida pelo player. FNV-1a 64 bit deterministico.
    std::uint64_t h=14695981039346656037ULL;
    auto field=[&](const std::string& value){
        for(const unsigned char c:value){h^=c;h*=1099511628211ULL;}
        h^=0xff;h*=1099511628211ULL;
    };
    field(item.code);field(item.path);field(item.title);
    field(std::to_string(static_cast<int>(item.type)));
    if(streaming::isItem(item))field(std::to_string(item.durationSeconds));
    std::ostringstream result;
    result<<std::hex<<std::setfill('0')<<std::setw(16)<<h;
    return result.str();
}

Block Timeline::reconcileKnownPending(const Block& source,
                                      const std::set<std::size_t>& pending) const {
    Block replacement=source;
    const auto pos=blockPosition(source.id);
    if(!pos)return replacement;
    const auto& old=blocks_[*pos];
    for(const auto index:pending){
        if(index>=replacement.items.size())continue;
        const Item unresolved=replacement.items[index];
        const auto wanted=removeAudioExtension(unresolved.code);
        if(wanted.empty())continue;
        // Compatibilidade com previews antigos sem texto do nome: nesses
        // dados o UID ainda identifica o slot antigo, mas somente se o
        // proprio marcador declarar __PENDENTE_TXT__. Um token NOMINAL
        // atual nunca deve cair neste atalho apos inserir/apagar itens.
        if(wanted=="__pendente_txt__"){
            const auto sameId=std::find_if(old.items.begin(),old.items.end(),
                [&](const Item& prev){return prev.id==unresolved.id;});
            if(sameId!=old.items.end()){
                replacement.items[index]=*sameId;
                replacement.items[index].id=unresolved.id;
            }
            continue;
        }
        const Item* match=nullptr;
        bool ambiguous=false;
        for(const auto& oldItem:old.items){
            if(oldItem.path.empty() || oldItem.title=="ITEM PENDENTE - NAO EXECUTAR")continue;
            if(removeAudioExtension(oldItem.title)!=wanted &&
               asciiFold(oldItem.code)!=wanted)continue;
            if(!match)match=&oldItem;
            else if(asciiFold(match->path)!=asciiFold(oldItem.path))ambiguous=true;
        }
        if(!match || ambiguous)continue; // manter pendente, nunca adivinhar
        replacement.items[index]=*match;
        replacement.items[index].id=unresolved.id; // id do slot, nao id do arquivo
    }
    return replacement;
}

bool Timeline::synchronizeSources(const std::vector<Block>& sourceBlocks,
                                  const std::string& today,
                                  const std::set<std::string>& protectedIds,
                                  SyncReport& report,
                                  const SourceBaselines* sourceBaselines,
                                  const std::set<std::string>* mergeableManualIds,
                                  bool approveUntrackedMerge,
                                  const std::map<std::string,std::set<std::size_t>>* unresolvedSlots,
                                  bool approveUntrackedSourceReplace,
                                  bool restoreMissingToday, int nowMinute,
                                  const std::set<std::string>* authoritativeGradeIds) {
    report=SyncReport{};
    const auto fail=[&](const std::string& reason){report.failureReason=reason;return false;};
    if (!validDate(today)) return fail("Data da conferencia invalida: "+today);
    // Primeiro validar a nova fotografia inteira; nenhum erro pode resultar
    // numa substituicao parcial da playlist operacional.
    std::set<std::string> incomingBlockIds;
    for (const auto& block : sourceBlocks) {
        if (block.id.empty() || !validDate(block.date) ||
            block.minuteOfDay < 0 || block.minuteOfDay >= 1440 ||
            (block.type != BlockType::Musical && block.type != BlockType::Commercial) ||
            !incomingBlockIds.insert(block.id).second)
            return fail("Bloco da fonte com ID/horario repetido: "+block.id);
        std::set<std::string> localItems;
        for (const auto& item : block.items)
            if (!validItem(item) || !localItems.insert(item.id).second)
                return fail("Item invalido/ID repetido no TXT: "+block.id+" / "+item.id);
    }
    // Excecao explicita: reparar uma data civil INTEIRAMENTE ausente, com AR parado.
    // Nao recriar um bloco apagado dentro de um dia que ja existe.
    const bool recoverToday = restoreMissingToday && !currentId_ &&
        std::none_of(blocks_.begin(),blocks_.end(),[&](const Block& b){return b.date==today;});
    if(recoverToday) {
        bool hasItems=false;
        for(const auto& b:sourceBlocks) {
            if(b.date!=today)continue;
            // Uma marca de historico sem bloco correspondente exige conferencia,
            // mas um arquivo ausente NAO impede recuperar o dia inteiro.
            if(protectedIds.contains(b.id))
                return fail("Dia atual ausente: historico protegido: "+b.id);
            const auto pending=unresolvedSlots ? unresolvedSlots->find(b.id)
                : std::map<std::string,std::set<std::size_t>>::const_iterator{};
            const bool hasPending=unresolvedSlots && pending!=unresolvedSlots->end();
            if(hasPending)for(const auto index:pending->second) {
                if(index>=b.items.size())return fail("Indice pendente invalido: "+b.id);
                const auto& item=b.items[index];
                if(item.title!="ITEM PENDENTE - NAO EXECUTAR" || !item.path.empty() ||
                   item.durationSeconds!=0 || item.type!=ItemType::Other)
                    return fail("Marcador pendente inseguro: "+b.id);
            }
            for(std::size_t i=0;i<b.items.size();++i)
                if((!hasPending || !pending->second.contains(i)) &&
                   b.items[i].title!="ITEM PENDENTE - NAO EXECUTAR" &&
                   b.items[i].title!="ITEM PENDENTE - NÃO EXECUTAR")hasItems=true;
        }
        if(!hasItems)return fail("Dia atual ausente: nenhum item resolvido na fonte");
    }
    SyncReport local;
    auto staged = blocks_;
    const auto active = currentId_ ? itemPosition(*currentId_) : std::nullopt;
    if (currentId_ && !active) return fail("Ancora NO AR ausente na Playlist");
    const auto activeClock = active ? std::optional<BlockClock>{clockOf(blocks_[active->block])}
                                    : std::nullopt;
    std::set<std::string> idsSeen;
    std::set<std::string> relabelled;
    for (const auto& incoming : sourceBlocks) {
        const auto existing = blockPosition(incoming.id);
        const bool dailyGrade=authoritativeGradeIds && authoritativeGradeIds->contains(incoming.id) &&
            incoming.id.starts_with("GRADE|");
        const bool futureClock=incoming.date>today ||
            (incoming.date==today && nowMinute>=0 && incoming.minuteOfDay>nowMinute);
        // Only explicit, verified daily GRADE publications can override a
        // manual conflict; never override a sealed or already started block.
        const bool sourceWins=dailyGrade && futureClock &&
            (!activeClock || clockOf(incoming)>*activeClock) &&
            (!protectedIds.contains(incoming.id) ||
             (mergeableManualIds && mergeableManualIds->contains(incoming.id)));
        if (existing) {
            const auto& old = blocks_[*existing];
            // Alteracao de data/hora/tipo sob um ID existente e inconsistente.
            // Recusar tudo, nao apenas um bloco.
            if (old.date != incoming.date || old.minuteOfDay != incoming.minuteOfDay ||
                old.type != incoming.type)
                return fail("Bloco mudou data, horario ou tipo sob mesmo ID: "+incoming.id);
            // Historico e NO AR sempre protegidos.
            if (old.date < today || (active && *existing < active->block) ||
                (dailyGrade && incoming.date==today && nowMinute>=0 &&
                 incoming.minuteOfDay<=nowMinute && (!active || *existing!=active->block))) {
                ++local.protectedBlocks;
                continue;
            }
            Block safeIncoming=incoming;
            if(unresolvedSlots){
                const auto pending=unresolvedSlots->find(incoming.id);
                if(pending!=unresolvedSlots->end()){
                    safeIncoming=reconcileKnownPending(incoming,pending->second);
                    for(const auto index:pending->second){
                        if(index<safeIncoming.items.size() &&
                           safeIncoming.items[index].title!="ITEM PENDENTE - NAO EXECUTAR")
                            ++local.preservedPendingItems;
                    }
                }
            }
            // An unresolved catalog reference is not a proven TXT edit.
            // Never merge a missing placeholder into a manually changed block.
            // Keep its prior source baseline as well, so the next complete
            // source can still be compared with the actual previous TXT.
            if(!sourceWins && mergeableManualIds && mergeableManualIds->contains(old.id) && unresolvedSlots){
                const auto pending=unresolvedSlots->find(incoming.id);
                if(pending!=unresolvedSlots->end()){
                    const bool incomplete=std::any_of(pending->second.begin(),pending->second.end(),
                        [&](std::size_t index){
                            return index>=safeIncoming.items.size() ||
                                safeIncoming.items[index].path.empty() ||
                                safeIncoming.items[index].title=="ITEM PENDENTE - NAO EXECUTAR";
                        });
                    bool edited=true;
                    if(sourceBaselines){
                        const auto prior=sourceBaselines->find(old.id);
                        if(prior!=sourceBaselines->end()){
                            edited=prior->second.size()!=old.items.size();
                            if(!edited)for(std::size_t j=0;j<old.items.size();++j){
                                if(sourceSignature(old.items[j])!=prior->second[j]){edited=true;break;}
                            }
                        }
                    }
                    if(incomplete && edited){
                        ++local.protectedBlocks;
                        local.skippedSourceBlockIds.insert(incoming.id);
                        continue;
                    }
                }
            }
            const bool liveBlock = active && *existing == active->block;
            const bool fixedEditable = !liveBlock &&
                (!protectedIds.contains(old.id) || (mergeableManualIds && mergeableManualIds->contains(old.id))) &&
                (incoming.date>today || (incoming.date==today && nowMinute>=0 && incoming.minuteOfDay>nowMinute));
            if(fixedEditable && !old.fixedOverride && (old.hardStart!=incoming.hardStart || old.flexibleStart!=incoming.flexibleStart)) {
                auto target=std::find_if(staged.begin(),staged.end(),[&](const Block& b){return b.id==incoming.id;});
                if(target==staged.end())return fail("Bloco FIXO alvo nao encontrado");
                target->hardStart=incoming.hardStart;
                target->flexibleStart=incoming.hardStart && incoming.flexibleStart;
                if(!target->flexibleStart || !old.flexibleStart)target->fixedWaitSeconds=-1;
                relabelled.insert(incoming.id);
            }
            // Nome do TXT e metadado visual, independente dos itens editados.
            // Nunca alterar o bloco iniciado, historico ou lacrado.
            if(!liveBlock && old.label!=incoming.label &&
               (!protectedIds.contains(old.id) ||
                (mergeableManualIds && mergeableManualIds->contains(old.id)))){
                auto target=std::find_if(staged.begin(),staged.end(),
                    [&](const Block& b){return b.id==incoming.id;});
                if(target==staged.end())return fail("Bloco alvo nao encontrado: "+incoming.id);
                target->label=incoming.label;
                relabelled.insert(incoming.id);
            }
            if(liveBlock) {
                // Um bloco iniciado ainda pode ter 10 musicas a tocar. Somente
                // o PREFIXO executado e imutavel. A ancora NO AR deve ser
                // a mesma ocorrencia e o mesmo arquivo; caso contrario nao
                // existe reconciliacao segura para a parte ainda pendente.
                if(active->item>=safeIncoming.items.size() ||
                   active->item>=old.items.size() ||
                   safeIncoming.items[active->item].id!=old.items[active->item].id ||
                   sourceSignature(safeIncoming.items[active->item])!=
                       sourceSignature(old.items[active->item])) {
                    ++local.protectedBlocks;
                    ++local.skippedActiveBlocks;
                    local.skippedSourceBlockIds.insert(incoming.id);
                    continue;
                }
            }
            if(sourceWins){
                local.authoritativeGradeApplied.insert(incoming.id);
                ++local.forcedSourceBlocks;
            }
            if(!sourceWins && protectedIds.contains(old.id)) {
                // Bloqueio de historico nunca representa edicao manual futura.
                if(!mergeableManualIds || !mergeableManualIds->contains(old.id)) {
                    ++local.protectedBlocks;
                    continue;
                }
                const auto baseline=sourceBaselines ? sourceBaselines->find(old.id)
                                                    : SourceBaselines::const_iterator{};
                const bool untracked=!sourceBaselines || baseline==sourceBaselines->end();
                if(untracked && !approveUntrackedMerge && !approveUntrackedSourceReplace) {
                    // Sem baseline legado, NAO temos como distinguir com
                    // certeza se o operador mexeu no bloco. Pedir escolha
                    // explicita: TXT SUBSTITUI ou MESCLAR, nunca adivinhar.
                    ++local.untrackedManualBlocks;
                    local.untrackedManualIds.insert(old.id);
                    ++local.protectedBlocks;
                    continue;
                }
                if(untracked && approveUntrackedSourceReplace){
                    // Autorizacao explicita: em bloco legado sem prova de
                    // edicao local, o TXT passa a ser a fonte de verdade.
                    ++local.forcedSourceBlocks;
                }else{
                    bool localChanged=true;
                    if(!untracked){
                        const auto& prior=baseline->second;
                        localChanged=prior.size()!=old.items.size();
                        if(!localChanged)for(std::size_t i=0;i<prior.size();++i){
                            if(sourceSignature(old.items[i])!=prior[i]){localChanged=true;break;}
                        }
                    }
                    if(!localChanged){
                        // Sinal legado falso de "manual": a Playlist
                        // corresponde integralmente ao TXT anterior.
                        // Uma edicao SOMENTE no TXT DEVE SUBSTITUIR.
                        ++local.sourceOnlyUpdatedBlocks;
                    }else{
                        if(untracked){
                            // O operador autorizou ADICIONAR em estado legado
                            // sem historico. Nao remover nenhum item local.
                            auto merged=old.items;
                            std::map<std::string,int> sourceCounts;
                            for(std::size_t i=0;i<safeIncoming.items.size();++i){
                                if(liveBlock && i<=active->item)continue;
                                if(unresolvedSlots){
                                    const auto it=unresolvedSlots->find(incoming.id);
                                    if(it!=unresolvedSlots->end() && it->second.contains(i))continue;
                                }
                                const Item& item=safeIncoming.items[i];
                                const auto sig=sourceSignature(item);
                                const int count=++sourceCounts[sig];
                                const int existing=static_cast<int>(std::count_if(merged.begin(),merged.end(),
                                    [&](const Item& oldItem){return sourceSignature(oldItem)==sig;}));
                                if(count<=existing)continue;
                                Item added=item;
                                if(std::any_of(merged.begin(),merged.end(),
                                    [&](const Item& v){return v.id==added.id;}))
                                    added.id=item.id+"~txt-"+sig;
                                for(unsigned j=2;std::any_of(merged.begin(),merged.end(),
                                    [&](const Item& v){return v.id==added.id;});++j)
                                    added.id=item.id+"~txt-"+sig+"-"+std::to_string(j);
                                merged.insert(merged.begin()+static_cast<std::ptrdiff_t>(std::min(i+1,merged.size())),
                                              std::move(added));
                                ++local.mergedTxtItems;
                            }
                            if(merged.size()!=old.items.size()){
                                auto target=std::find_if(staged.begin(),staged.end(),
                                    [&](const Block& b){return b.id==incoming.id;});
                                if(target==staged.end())return fail("Bloco alvo nao encontrado: "+incoming.id);
                                target->items=std::move(merged);
                                ++local.updatedBlocks;
                            relabelled.erase(incoming.id);
                            }
                            continue;
                        }
                        // Comparar CADA POSICAO com o TXT anterior.
                        // So une duas faixas quando ambas foram alteradas
                        // naquela posicao. Nos demais slots, substitui pelo
                        // arquivo TXT, sem reter falsos conflitos.
                        const auto combined=mergeSourceAndOperator(baseline->second,
                            old.items,safeIncoming.items);
                        if(!combined){++local.protectedBlocks;continue;}
                        auto merged=combined->items;
                        // Mesmo quando uma exclusao no TXT desloca indices,
                        // nao perder o tempo ja medido de arquivos inalterados.
                        // A identidade vem do arquivo, nunca da posicao.
                        for(auto& next:merged){
                            if(next.durationSeconds>0)continue;
                            const auto sig=sourceSignature(next);
                            auto known=std::find_if(old.items.begin(),old.items.end(),
                                [&](const Item& prev){return prev.durationSeconds>0 && sourceSignature(prev)==sig;});
                            if(known!=old.items.end())next.durationSeconds=known->durationSeconds;
                        }
                        if(liveBlock){
                            bool prefixOk=merged.size()>active->item;
                            if(prefixOk)for(std::size_t j=0;j<=active->item;++j)
                                if(merged[j].id!=old.items[j].id ||
                                   sourceSignature(merged[j])!=sourceSignature(old.items[j]))
                                    {prefixOk=false;break;}
                            if(!prefixOk){
                                ++local.skippedActiveBlocks;
                                ++local.protectedBlocks;
                                local.skippedSourceBlockIds.insert(incoming.id);
                                continue;
                            }
                        }
                        if(merged.size()!=old.items.size() ||
                           !std::equal(merged.begin(),merged.end(),old.items.begin(),old.items.end(),
                               [](const Item& a,const Item& b){
                                   return a.id==b.id && sourceSignature(a)==sourceSignature(b);
                               })){
                            auto target=std::find_if(staged.begin(),staged.end(),
                                [&](const Block& b){return b.id==incoming.id;});
                            if(target==staged.end())return fail("Bloco alvo nao encontrado: "+incoming.id);
                            target->items=std::move(merged);
                            ++local.updatedBlocks;
                            relabelled.erase(incoming.id);
                        }
                        local.mergedTxtItems+=combined->newTxtItems;
                        if(combined->concurrent)++local.verifiedConcurrentBlocks;
                        continue;
                    }
                }
            }
            auto replacement = safeIncoming.items;
            if(liveBlock) {
                // Nunca trocar o NO AR nem o historico dentro do mesmo bloco.
                // A identidade e o arquivo da ancora ja foram verificados.
                std::copy(old.items.begin(),old.items.begin()+
                    static_cast<std::ptrdiff_t>(active->item+1),replacement.begin());
            }
            // Preservar duracao medida pelo Qt somente se a identidade real
            // do audio e a posicao nao mudaram na fonte.
            for (auto& next : replacement) {
                for (const auto& previous : old.items) {
                    if (next.id == previous.id && next.code == previous.code &&
                        next.path == previous.path && next.title == previous.title &&
                        next.type == previous.type && !streaming::isItem(next)) {
                        next.durationSeconds = previous.durationSeconds;
                        break;
                    }
                }
            }
            auto matches = [&](const std::vector<Item>& a,const std::vector<Item>& b){
                if(a.size()!=b.size())return false;
                for(std::size_t j=0;j<a.size();++j) {
                    if(a[j].id!=b[j].id || a[j].code!=b[j].code ||
                       a[j].title!=b[j].title || a[j].path!=b[j].path ||
                       a[j].type!=b[j].type || a[j].durationSeconds!=b[j].durationSeconds)
                        return false;
                }
                return true;
            };
            // Sinal FIXO do dia corrente faz parte da estrutura diaria congelada.
            // Em dias futuros pode ser atualizado junto com os itens.
            if(!matches(old.items,replacement)) {
                // Uma nova insercao futura anterior pode deslocar os indices
                // de staged. NUNCA atualizar pelo indice da foto original:
                // isso poderia trocar itens de outro bloco (erro fantasma).
                auto target=std::find_if(staged.begin(),staged.end(),
                    [&](const Block& b){return b.id==incoming.id;});
                if(target==staged.end())return fail("Bloco alvo nao encontrado: "+incoming.id);
                target->items = std::move(replacement);
                ++local.updatedBlocks;
                relabelled.erase(incoming.id);
            }
        } else {
            if(unresolvedSlots && unresolvedSlots->contains(incoming.id)) {
                // So na recuperacao integral de HOJE os marcadores seguros
                // sao inseridos. Dias futuros e sincronizacao comum mantem
                // a protecao anterior.
                if(!(recoverToday && incoming.date==today)) {
                    ++local.skippedPendingBlocks;continue;
                }
                local.recoveredPendingItems+=unresolvedSlots->at(incoming.id).size();
            }
            // Dia ja carregado: estrutura IMUTAVEL. So dias posteriores
            // podem receber blocos novos dos editores TXT.
            if ((incoming.date < today || (incoming.date == today && !recoverToday && !sourceWins)) ||
                (activeClock && clockOf(incoming) <= *activeClock)) {
                ++local.newBlocksIgnoredToday;
                continue;
            }
            const auto comesBefore = [&](const Block& b) {
                if (clockOf(incoming) != clockOf(b)) return clockOf(incoming) < clockOf(b);
                return incoming.type == BlockType::Commercial && b.type == BlockType::Musical;
            };
            auto pos=std::find_if(staged.begin(),staged.end(),comesBefore);
            staged.insert(pos,incoming);
            if(sourceWins)local.authoritativeGradeApplied.insert(incoming.id);
            if(incoming.date==today)++local.updatedBlocks;
            else ++local.addedFutureBlocks;
        }
    }
    // A missing-audio placeholder is not a valid manual insertion. If a
    // verified source block no longer requests its code, do not retain it
    // through legacy manual protection or a partial merge. Never touch AR,
    // historical/sealed blocks, or a code still present in the current TXT.
    if(unresolvedSlots && nowMinute>=0)for(const auto& incoming:sourceBlocks){
        if(incoming.date<today || (incoming.date==today && incoming.minuteOfDay<=nowMinute))continue;
        const auto oldPos=blockPosition(incoming.id);
        if(!oldPos || (active && *oldPos<=active->block))continue;
        if(protectedIds.contains(incoming.id) &&
           (!mergeableManualIds || !mergeableManualIds->contains(incoming.id)))continue;
        auto target=std::find_if(staged.begin(),staged.end(),[&](const Block& b){return b.id==incoming.id;});
        if(target==staged.end())continue;
        const auto previousSize=target->items.size();
        std::erase_if(target->items,[&](const Item& item){
            if(!item.path.empty() || !(item.title.starts_with("AUDIO AUSENTE - ") ||
               item.title=="ITEM PENDENTE - NAO EXECUTAR"))return false;
            const auto code=asciiFold(item.code);
            if(code.empty() || code=="__pendente_txt__")return false;
            return std::none_of(incoming.items.begin(),incoming.items.end(),[&](const Item& wanted){
                return asciiFold(wanted.code)==code || removeAudioExtension(wanted.title)==removeAudioExtension(item.code);
            });
        });
        if(target->items.size()!=previousSize){++local.updatedBlocks;relabelled.erase(incoming.id);}
    }
    // Nao apagar blocos porque um arquivo TXT sumiu ou foi salvo parcialmente.
    // Comparar apenas a janela lida: os dias de uma janela 7d antiga nao
    // podem bloquear a leitura de uma janela automatica 3d.
    std::string throughDate=today;
    for(const auto& candidate : sourceBlocks)
        if(candidate.date>throughDate)throughDate=candidate.date;
    for(const auto& block : blocks_)
        if(block.id.starts_with("GRADE|") || block.id.starts_with("MAPA|"))
            if(block.date>=today && block.date<=throughDate &&
               !incomingBlockIds.contains(block.id))
                ++local.missingSourceBlocksPreserved;
    // Conferencia final de identidade unica, inclusive apos futuras insercoes.
    std::set<std::string> allBlocks,allItems;
    for(const auto& b:staged) {
        if(!allBlocks.insert(b.id).second)
            return fail("Bloco repetido ao gravar: "+b.id);
        for(const auto& i:b.items)
            if(!validItem(i) || !allItems.insert(i.id).second)
                return fail("Audio/ID repetido ao gravar em bloco "+b.id+": "+i.id);
    }
    local.updatedBlocks+=relabelled.size();
    if(local.updatedBlocks || local.addedFutureBlocks)
        if(!commit(std::move(staged)))
            return fail("A nova ordem nao preserva a ancora NO AR");
    report=std::move(local);
    return true;
}

bool Timeline::replaceFutureDay(const std::string& date,
                                const std::string& today,
                                const std::vector<Block>& dayBlocks,
                                const std::set<std::string>& protectedBlockIds,
                                bool operatorApproved,
                                std::string& error) {
    error.clear();
    if (!validDate(date) || !validDate(today) || date <= today) {
        error = "Data atual ou passada: substituicao integral proibida";
        return false;
    }
    if (dayBlocks.empty()) {
        error = "Fonte futura vazia: nunca apagar programacao sem blocos validos";
        return false;
    }
    // Jamais trocar a data que contem o audio em execucao, mesmo que o
    // relogio diga que a data ainda e futura (partida antecipada/testes).
    if (currentId_) {
        auto pos = itemPosition(*currentId_);
        if (!pos || blocks_[pos->block].date >= date) {
            error = "Reproducao alcancou a data solicitada";
            return false;
        }
    }
    std::set<std::string> allBlocks, allItems;
    for (const auto& b : blocks_) {
        if (b.date != date) {
            if (!allBlocks.insert(b.id).second) return false;
            for (const auto& i : b.items) if (!allItems.insert(i.id).second) return false;
        } else if (!operatorApproved && protectedBlockIds.contains(b.id)) {
            error = "Dia futuro contem edicao manual: precisa confirmacao explicita";
            return false;
        }
    }
    bool grade = false, mapa = false;
    for (const auto& b : dayBlocks) {
        if (b.date != date || b.id.empty() || b.minuteOfDay < 0 ||
            b.minuteOfDay >= 1440 || !allBlocks.insert(b.id).second) {
            error = "Bloco futuro invalido ou ID repetido";
            return false;
        }
        grade |= b.type == BlockType::Musical;
        mapa |= b.type == BlockType::Commercial;
        if (b.type != BlockType::Musical && b.type != BlockType::Commercial) {
            error = "Tipo de bloco invalido"; return false;
        }
        for (const auto& i : b.items) {
            if (!validItem(i) || !allItems.insert(i.id).second) {
                error = "Audio invalido ou identidade repetida"; return false;
            }
        }
    }
    if (!grade || !mapa) {
        error = "Dia incompleto: GRADE e MAPA devem estar presentes";
        return false;
    }
    auto staged = blocks_;
    staged.erase(std::remove_if(staged.begin(), staged.end(),
        [&](const Block& b) { return b.date == date; }), staged.end());
    staged.insert(staged.end(), dayBlocks.begin(), dayBlocks.end());
    std::stable_sort(staged.begin(), staged.end(), [](const Block& a, const Block& b) {
        if (clockOf(a) != clockOf(b)) return clockOf(a) < clockOf(b);
        return a.type == BlockType::Commercial && b.type == BlockType::Musical;
    });
    // Uma releitura identica nunca deve apagar duracoes descobertas pelo player
    // ou piscar a grade. Comparar a identidade e os metadados primeiro.
    auto equivalent = [](const Block& a,const Block& b) {
        if (a.id!=b.id || a.date!=b.date || a.minuteOfDay!=b.minuteOfDay ||
            a.type!=b.type || a.label!=b.label || a.hardStart!=b.hardStart || a.flexibleStart!=b.flexibleStart || a.fixedWaitSeconds!=b.fixedWaitSeconds || a.fixedOverride!=b.fixedOverride ||
            a.items.size()!=b.items.size()) return false;
        for(std::size_t n=0;n<a.items.size();++n){
            const auto& x=a.items[n];const auto& y=b.items[n];
            if(x.id!=y.id || x.code!=y.code || x.title!=y.title ||
               x.path!=y.path || x.type!=y.type) return false;
        }
        return true;
    };
    // Recuperar duracoes dos mesmos audios (sem associar pelo indice, que
    // poderia mudar ao reorganizar o bloco).
    for(auto& target:staged){
        if(target.date!=date)continue;
        auto old=std::find_if(blocks_.begin(),blocks_.end(),
            [&](const Block& b){return b.id==target.id;});
        if(old==blocks_.end())continue;
        if(old->fixedOverride&&!operatorApproved){target.hardStart=old->hardStart;target.flexibleStart=old->flexibleStart;target.fixedWaitSeconds=old->fixedWaitSeconds;target.fixedOverride=true;}
        for(auto& item:target.items){
            auto previous=std::find_if(old->items.begin(),old->items.end(),
                [&](const Item& other){return other.id==item.id &&
                    other.code==item.code && other.path==item.path &&
                    other.title==item.title && other.type==item.type;});
            if(previous!=old->items.end()&&!streaming::isItem(item)) item.durationSeconds=previous->durationSeconds;
        }
    }
    if(staged.size()==blocks_.size() &&
       std::equal(staged.begin(), staged.end(), blocks_.begin(), equivalent)) return true;
    return commit(std::move(staged));
}

std::optional<std::string> Timeline::startBlockForTime(const std::string& date, int minuteOfDay) const {
    if (!validDate(date) || minuteOfDay < 0 || minuteOfDay >= 1440) return std::nullopt;
    std::optional<std::size_t> upcomingBlock;
    std::optional<std::size_t> mostRecentBlock;
    const BlockClock target{date, minuteOfDay};
    for (std::size_t bi = 0; bi < blocks_.size(); ++bi) {
        // PLAY civil: nunca usar ontem ou amanha como substituto de hoje.
        if (blocks_[bi].date < date || blocks_[bi].items.empty()) continue;
        if (blocks_[bi].date > date) break;
        if (clockOf(blocks_[bi]) >= target) { upcomingBlock = bi; break; }
        // Primeiro item do ultimo horario de hoje, se nao houver proximo.
        if (!mostRecentBlock || blocks_[*mostRecentBlock].minuteOfDay != blocks_[bi].minuteOfDay)
            mostRecentBlock = bi;
    }
    if (!upcomingBlock) upcomingBlock = mostRecentBlock;
    if (!upcomingBlock) return std::nullopt;
    return blocks_[*upcomingBlock].id;
}

bool Timeline::startAt(const std::string& date, int minuteOfDay) {
    if(currentId_)return false;
    const auto chosen=startBlockForTime(date,minuteOfDay);
    if(!chosen)return false;
    const auto pos=blockPosition(*chosen);
    if(!pos || blocks_[*pos].items.empty())return false;
    currentId_ = blocks_[*pos].items.front().id;
    currentPosition_=Pos{*pos,0};
    exhausted_ = false;
    ++revision_;
    return true;
}

bool Timeline::startFromBeginning() {
    if (currentId_) return false;
    const auto first = nextPosition(0, 0);
    if (!first) return false;
    currentId_ = blocks_[first->block].items[first->item].id;
    currentPosition_=first;
    exhausted_ = false;
    ++revision_;
    return true;
}

bool Timeline::next() {
    // Nunca parte do zero sozinho: stop() e fim de grade bloqueiam next().
    if (!currentId_) return false;
    const auto active = itemPosition(*currentId_);
    if (!active) return false;
    const auto next = nextPosition(active->block, active->item + 1);
    if (!next) {
        currentId_.reset();
        currentPosition_.reset();
        queuedIds_.clear();
        exhausted_ = true;
        ++revision_;
        return false;
    }
    currentId_ = blocks_[next->block].items[next->item].id;
    currentPosition_=next;
    ++revision_;
    return true;
}

bool Timeline::setFixedRule(const std::string& id,bool fixed,bool flexible,int waitSeconds,
                            const std::string& today,int nowMinute,const std::set<std::string>& sealed,bool localOverride) {
    const auto pos=blockPosition(id);
    if(!pos || !validDate(today) || nowMinute<0 || nowMinute>=1440 || sealed.contains(id) || waitSeconds< -1 || waitSeconds>3600)return false;
    const auto& old=blocks_[*pos];
    if(old.date<today || (old.date==today && old.minuteOfDay<=nowMinute))return false;
    if(currentId_){const auto active=itemPosition(*currentId_);if(!active || *pos<=active->block)return false;}
    auto staged=blocks_;auto& b=staged[*pos];
    b.hardStart=fixed;b.flexibleStart=fixed&&flexible;b.fixedWaitSeconds=b.flexibleStart?waitSeconds:-1;b.fixedOverride=localOverride;
    if(b.hardStart==old.hardStart && b.flexibleStart==old.flexibleStart && b.fixedWaitSeconds==old.fixedWaitSeconds && b.fixedOverride==old.fixedOverride)return true;
    return commit(std::move(staged));
}

bool Timeline::jumpToFixedBlock(const std::string& blockId) {
    if(!currentId_) return false;
    const auto active=itemPosition(*currentId_);
    const auto destination=blockPosition(blockId);
    if(!active || !destination || *destination<=active->block) return false;
    const Block& target=blocks_[*destination];
    if(!target.hardStart || target.items.empty()) return false;
    currentId_=target.items.front().id;
    currentPosition_=Pos{*destination,0};
    queuedIds_.clear(); // salto FIXO interrompe explicitamente a fila antiga
    exhausted_=false;
    ++revision_;
    return true;
}

void Timeline::stop() {
    if (currentId_ || exhausted_) ++revision_;
    queuedIds_.clear();
    currentId_.reset();
    currentPosition_.reset();
    exhausted_ = false;
}

std::optional<Item> Timeline::current() const {
    if (!currentId_) return std::nullopt;
    const auto pos = itemPosition(*currentId_);
    if (!pos) return std::nullopt;
    return blocks_[pos->block].items[pos->item];
}

std::optional<Item> Timeline::upcoming() const {
    if (!currentId_) {
        const auto first = nextPosition(0,0);
        return first ? std::optional<Item>{blocks_[first->block].items[first->item]} : std::nullopt;
    }
    const auto pos = itemPosition(*currentId_);
    if (!pos) return std::nullopt;
    const auto next = nextPosition(pos->block, pos->item+1);
    return next ? std::optional<Item>{blocks_[next->block].items[next->item]} : std::nullopt;
}

std::optional<std::string> Timeline::currentBlockId() const {
    if (!currentId_) return std::nullopt;
    const auto pos = itemPosition(*currentId_);
    return pos ? std::optional<std::string>{blocks_[pos->block].id} : std::nullopt;
}

std::vector<Timeline::Eta> Timeline::estimateUpcoming(std::optional<int> remaining,
        const std::unordered_map<std::string,int>& usefulDurations) const {
    std::vector<Eta> result;
    if (!currentId_) return result;
    const auto pos = itemPosition(*currentId_);
    if (!pos) return result;
    std::optional<std::int64_t> offset;
    if (remaining && *remaining >= 0 && blocks_[pos->block].items[pos->item].type != ItemType::Pause)
        offset = static_cast<std::int64_t>(*remaining);
    for (std::size_t bi = pos->block; bi < blocks_.size(); ++bi) {
        const auto first = bi == pos->block ? pos->item+1 : 0;
        for (std::size_t ii = first; ii < blocks_[bi].items.size(); ++ii) {
            const auto& item = blocks_[bi].items[ii];
            result.push_back({item.id, offset});
            if(forecast::isPendingItem(item))continue;
            const auto it=usefulDurations.find(item.id);
            const int seconds=it==usefulDurations.end()?item.durationSeconds:it->second;
            if (item.type == ItemType::Pause || seconds <= 0) {
                offset.reset();
            } else if (offset) {
                const auto limit = std::numeric_limits<std::int64_t>::max();
                if (*offset > limit - seconds) offset.reset();
                else *offset += seconds;
            }
        }
    }
    return result;
}

} // namespace catarina

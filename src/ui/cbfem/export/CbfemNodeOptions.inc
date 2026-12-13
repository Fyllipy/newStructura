// Expressao lambda incluida em MainWindowRibbon.cpp (precisa dos membros privados da janela). Monta, para um no, a ligacao ja gravada e
// as tipologias compativeis com as barras, com as funcoes que o proprio Structura usa em "Nova ligacao". Nada e gravado no projeto: a
// lista de ligacoes so e trocada enquanto a posicao no espaco e calculada e volta ao original.
[this](int nodeId) -> QList<Structura::Cbfem::ExportOption> {
    namespace Services = Structura::App::Services;
    using Structura::App::ProjectData::NodeConnection;
    using Services::ConnectionCatalog;
    using Services::ConnectionService;
    constexpr int kMaxOptions = 48;

    const double lengthFactor = Services::SectionPropertiesService::unitFactors(m_materials).second;
    std::array<double, 3> node {};
    bool found = false;
    for (const auto &n : m_sceneController->nodeInfos()) {
        if (n.externalId == nodeId) {
            node = {n.x, n.y, n.z};
            found = true;
        }
    }
    if (!found) {
        return {};
    }

    struct End {
        ConnectionEndRef ref;
        SceneController::BarInfo bar;
        std::array<double, 3> dir {};
        double depth {0.0};
    };
    std::vector<End> ends;
    const auto sceneBars = m_sceneController->bars();
    for (const auto &r : connectionBarsAtNode(nodeId)) {
        const double l = std::sqrt(r.dx * r.dx + r.dy * r.dy + r.dz * r.dz);
        for (const auto &bar : sceneBars) {
            if (bar.externalId == r.memberId && l > 0.0) {
                const auto g = connectionSectionInfo(bar.sectionId).geometry;
                ends.push_back({r, bar, {r.dx / l, r.dy / l, r.dz / l}, g.value(QStringLiteral("d"), g.value(QStringLiteral("D"), 0.0))});
            }
        }
    }
    const auto dot = [](const std::array<double, 3> &a, const std::array<double, 3> &b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    const auto vertical = [](const End &e) { return std::abs(e.dir[2]) > 0.9; };
    /// Barra de apoio de `beam`: outra barra nao alinhada; pilar de preferencia, depois a de maior altura.
    const auto supportOf = [&](const End &beam) {
        const End *best = nullptr;
        for (const End &e : ends) {
            if (e.ref.memberId == beam.ref.memberId || std::abs(dot(e.dir, beam.dir)) > 0.985) {
                continue;
            }
            if (!best || std::make_pair(vertical(e), e.depth) > std::make_pair(vertical(*best), best->depth)) {
                best = &e;
            }
        }
        return best;
    };
    const auto continued = [&](const End &beam) {
        return std::any_of(ends.begin(), ends.end(), [&](const End &e) { return e.ref.memberId != beam.ref.memberId && dot(e.dir, beam.dir) < -0.985; });
    };

    std::vector<NodeConnection> candidates;
    std::size_t saved = 0;
    for (const auto &c : std::as_const(m_extras.connections)) {
        if (c.nodeId == nodeId) {
            candidates.push_back(c);
            ++saved;
        }
    }

    const auto rows = Services::TypologyCapabilityService::list();
    const auto steel = Services::MaterialLibrary::findSteel(m_extras.design.defaultSteel);
    const double plateFy = steel ? steel->fy : 250.0, plateFu = steel ? steel->fu : 400.0;
    const Services::ConnectionService::MemberLookup lookup = [this](int memberId) { return connectionModelMember(memberId); };
    // geometria antes, tipologia depois: as quatro tipologias de origem de cada barra aparecem antes das variantes do catalogo
    for (const bool variants : {false, true}) {
        for (const auto &row : rows) {
            const int type = row.type, base = ConnectionCatalog::baseType(type);
            if (ConnectionCatalog::isCatalog(type) != variants) {
                continue;
            }
            const bool braced = base == NodeConnection::kTubular || ConnectionCatalog::usesBraces(type);
            for (const End &end : ends) {
                if (static_cast<int>(candidates.size()) >= kMaxOptions) {
                    break;
                }
                const End *support = supportOf(end);
                const bool inclined = std::abs(end.dir[2]) > 0.1 && !vertical(end);
                const auto *entry = ConnectionCatalog::isCatalog(type) ? ConnectionCatalog::find(type) : nullptr;
                bool fits = false;
                const auto family = connectionSectionInfo(end.bar.sectionId).family;
                const bool beamOnSupport = support && !vertical(end) && !inclined;
                if (entry && entry->legacyType < 0 && !braced) {   // familias proprias do catalogo
                    using Family = ConnectionCatalog::Family;
                    switch (entry->family) {
                    case Family::WebShear:
                    case Family::Moment:
                    case Family::FlexEndPlate: fits = beamOnSupport; break;
                    case Family::EndPlateSplice: fits = beamOnSupport || (continued(end) && !vertical(end)); break;
                    case Family::CoverSplice: fits = continued(end); break;
                    case Family::TubeSplice:
                        fits = continued(end) && ConnectionService::sectionClass(family, {}) == ConnectionService::SectionClass::RoundTube;
                        break;
                    case Family::Pin: fits = inclined; break;
                    case Family::TrussNode:
                    case Family::Composite: fits = false; break;   // a trelica entra por `braced`; a mista depende da laje
                    }
                    if (entry->vertical) {
                        fits = vertical(end) && continued(end);
                    }
                } else if (braced) {   // o banzo: so ha no de trelica quando chega uma diagonal
                    fits = support && !vertical(end) && !inclined
                           && std::any_of(ends.begin(), ends.end(), [&](const End &e) { return std::abs(e.dir[2]) > 0.1 && !vertical(e); });
                } else if (base == NodeConnection::kShearTab || base == NodeConnection::kDoubleAngle || base == NodeConnection::kEndPlate) {
                    fits = beamOnSupport;
                } else if (base == NodeConnection::kSplice) {
                    fits = continued(end);
                } else if (base == NodeConnection::kGusset) {
                    fits = support && inclined;
                } else if (base == NodeConnection::kBasePlate) {
                    fits = vertical(end) && std::all_of(ends.begin(), ends.end(), [](const End &e) { return e.dir[2] > 0.9; });
                } else if (base == NodeConnection::kColdFormed) {   // nao se oferece para perfil laminado ou soldado
                    fits = !vertical(end) && !family.contains(QLatin1String("Laminado")) && !family.contains(QLatin1String("Soldado"));
                }
                if (!fits) {
                    continue;
                }
                const bool already = std::any_of(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(saved),
                                                 [&](const NodeConnection &c) { return c.type == type && c.memberId == end.ref.memberId; });
                if (already) {
                    continue;
                }
                NodeConnection c;
                if (braced) {
                    c = makeBracedConnection(type, end.bar, nodeId, false);
                } else {
                    const auto beam = connectionBeamInfo(connectionSectionInfo(end.bar.sectionId), end.ref.memberId);
                    c = ConnectionService::interactiveDefaults(type, beam, plateFy, plateFu);
                    if (support && (base == NodeConnection::kShearTab || base == NodeConnection::kDoubleAngle || base == NodeConnection::kGusset
                                    || base == NodeConnection::kEndPlate || (entry && entry->usesSupport))) {
                        attachConnectionToSupport(c, end.bar, nodeId, support->ref.memberId);
                    }
                }
                c.id = 100000 + static_cast<int>(candidates.size());
                c.memberId = end.ref.memberId;
                c.atEnd = end.ref.atEnd;
                c.nodeId = nodeId;
                if (ConnectionService::profileViolations(c, lookup).isEmpty()) {
                    candidates.push_back(c);
                }
            }
        }
    }

    QVector<ConnectionPlacementInfo> placements;
    {
        const auto original = m_extras.connections;
        const auto restore = qScopeGuard([this, &original] { m_extras.connections = original; });
        m_extras.connections = QVector<NodeConnection>(candidates.begin(), candidates.end());
        placements = connectionPlacements();
    }

    QList<Structura::Cbfem::ExportOption> options;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const NodeConnection &c = candidates[i];
        Structura::Cbfem::ExportOption o;
        o.connectionId = i < saved ? c.id : 0;
        o.memberId = c.memberId;
        o.atEnd = c.atEnd;
        o.type = c.type;
        o.baseType = ConnectionCatalog::baseType(c.type);
        o.typeName = ConnectionService::typeName(c.type);
        for (const auto &row : rows) {
            if (row.type == c.type) {
                o.group = row.group;
            }
        }
        o.values = c.values;
        for (const auto &grade : Structura::Design::Connections::boltGrades()) {
            if (QString::fromStdString(grade.name) == c.grade) {
                o.values.insert(QStringLiteral("boltFub"), grade.fub);
                o.values.insert(QStringLiteral("boltFyb"), grade.fyb);
            }
        }
        const auto fab = Services::FabricationModel::fromConnection(c);
        for (const auto &part : fab.parts) {
            if (part.kind == Services::FabPart::Kind::Plate) {
                o.parts << QStringLiteral("%1 x %2").arg(part.quantity).arg(part.name);
            }
        }
        for (const auto &bolt : fab.bolts) {
            o.parts << QStringLiteral("%1 x parafuso M%2 x %3 %4").arg(bolt.quantity).arg(bolt.diameter).arg(bolt.length).arg(bolt.grade.isEmpty() ? c.grade : bolt.grade);
        }
        for (const auto &weld : fab.welds) {
            o.parts << QStringLiteral("filete %1 mm, %2 mm no total").arg(weld.leg).arg(std::round(weld.totalLength));
        }
        for (const auto &weld : fab.grooveWelds) {
            o.parts << QStringLiteral("penetração total %1 mm, %2 mm no total").arg(weld.leg).arg(std::round(weld.totalLength));
        }
        for (const auto &cope : fab.copes) {
            o.copes.append({cope.top, cope.length, cope.depth});
            o.parts << QStringLiteral("recorte da mesa %1: %2 x %3 mm").arg(cope.top ? QStringLiteral("superior") : QStringLiteral("inferior")).arg(cope.length).arg(cope.depth);
        }
        for (const auto &p : std::as_const(placements)) {
            if (p.index != static_cast<int>(i)) {
                continue;
            }
            o.trimMm = o.baseType == NodeConnection::kSplice ? p.trimMm + c.values.value(QStringLiteral("gap"), 0.0) / 2.0 : p.trimMm;
            Services::ConnectionSolids::Frame frame;
            frame.origin = {(p.origin[0] - node[0]) * lengthFactor, (p.origin[1] - node[1]) * lengthFactor, (p.origin[2] - node[2]) * lengthFactor};
            frame.s = p.s;
            frame.t = p.t;
            frame.u = p.u;
            frame.scale = 1.0;
            auto primitives = Services::ConnectionSolids::fabrication(c);
            primitives.erase(std::remove_if(primitives.begin(), primitives.end(),
                                            [&](const Services::ConnectionSolids::Primitive &q) {
                                                using Role = Services::ConnectionSolids::Role;
                                                return q.role == Role::Member || q.role == Role::Marker
                                                       || (q.role == Role::Concrete && o.baseType != NodeConnection::kBasePlate);
                                            }),
                             primitives.end());
            Services::ConnectionSolids::Mesh mesh;
            Services::ConnectionSolids::append(mesh, primitives, frame, 0.0);
            for (const auto &point : mesh.points) {
                o.points << std::round(point[0] * 10.0) / 10.0 << std::round(point[1] * 10.0) / 10.0 << std::round(point[2] * 10.0) / 10.0;
            }
            for (std::size_t t = 0; t < mesh.triangles.size(); ++t) {
                const auto &triangle = mesh.triangles[t];
                const std::size_t at = mesh.colors.size() == mesh.points.size() ? static_cast<std::size_t>(triangle[0]) : t;
                for (int k = 0; k < 3; ++k) {
                    o.triangles << triangle[static_cast<std::size_t>(k)];
                    o.colors << (at < mesh.colors.size() ? mesh.colors[at][static_cast<std::size_t>(k)] : 128);
                }
            }
        }
        options.append(o);
    }
    return options;
}

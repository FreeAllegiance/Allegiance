    Changeable<ZString> m_pstrTargetSignature{new SimpleModifiableValue<ZString>("")};
    bool m_bSignatureBound = false;

    // The same sources as the old panel (TargetDisplay in dialog.mdl), and as GHTTI there for the time to intercept
    void ReadTarget(const FlyingValues& values)
    {
        std::string signature;
        ModelData* pdata = values.pdataTarget;
        const bool bHasTarget = pdata->IsNotNull();
        if (bHasTarget) {
            // from inside a base the distance would be from where the ship was last
            const float range = m_view == viewCommandInBase ? -1.0f : pdata->GetRange();
            const float speed = pdata->GetSpeed();

            if (c_bTargetSignature) {
                ImodelIGC* model = pdata->GetModel();
                IclusterIGC* cluster = model->GetCluster();
                IshipIGC* ship = trekClient.GetShip();
                IshipIGC* source = ship ? ship->GetSourceShip() : nullptr;
                IsideIGC* side = trekClient.GetSide();
                TargetSight sight;
                sight.hasTarget = bHasTarget;
                sight.inScene = cluster && cluster == GetWindow()->GetSceneCluster();
                sight.visible = sight.inScene && model->GetVisibleF();
                sight.canSee = sight.visible && source && source->CanSee(model);
                sight.current = sight.canSee && side && model->GetCurrentEye(side);
                if (IsFeatureOn(Feature::TargetSignature) && ShowsTargetSignature(sight)) {
                    IsideIGC* targetSide = model->GetSide();
                    const float factor = targetSide ? targetSide->GetGlobalAttributeSet().GetAttribute(c_gaSignature) : 1.0f;
                    signature = GetTargetSignature(sight, model->GetSignature(), factor);
                }

                const Color color = GetPanelColor(model, pdata->GetSideColor());
                const bool bind = !m_bSignatureBound || m_pfTargetRed->GetValue() != color.R()
                    || m_pfTargetGreen->GetValue() != color.G() || m_pfTargetBlue->GetValue() != color.B();
                SetTargetColor(color);
                if (bind) {
                    ReplaceItem(m_plistTargetSide, {
                        { "Red", TypeExposer<float>::Create(color.R()) },
                        { "Green", TypeExposer<float>::Create(color.G()) },
                        { "Blue", TypeExposer<float>::Create(color.B()) },
                        { "Signature", Expose<ZString>(m_pstrTargetSignature) },
                    });
                    m_bSignatureBound = true;
                }
            }
            else
                SetTargetColor(GetPanelColor(pdata->GetModel(), pdata->GetSideColor()));    // as its marker
            SetIfChanged<ZString>(m_pstrTargetName, pdata->GetName() + ": " + pdata->GetModelTypeDesc());
            const bool bShip = pdata->GetModelType() == (float)OT_ship;
            const TargetBars bars = GetTargetBars((pdata->GetModel()->GetAttributes() & c_mtDamagable) != 0,
                bShip || pdata->GetModelType() == (float)OT_station, IsConditionKnown(pdata->GetModel()));
            SetIfChanged<bool>(m_pbTargetIsShip, bShip);
            SetIfChanged<bool>(m_pbTargetHasArmor, bars.bArmor);
            SetIfChanged<bool>(m_pbTargetHasShield, bars.bShield);
            SetText(m_pstrTargetBonus, std::to_string(RoundFlyingNumber(values.fTargetExperience)));
            SetIfChanged<float>(m_pfTargetArmor, GetBarFraction(pdata->GetPercentHitPoints()));
            SetIfChanged<float>(m_pfTargetShield, GetBarFraction(pdata->GetPercentShields()));
            SetText(m_pstrTargetRange, GetRangeText(range, (PCC)pdata->GetSectorName()));
            SetText(m_pstrTargetSpeed, GetSpeedText(speed));
            SetText(m_pstrTargetIntercept, GetInterceptText(range, values.pdataMe->GetSpeed(), speed));
            SetIfChanged<bool>(m_pbTargetInRange, values.bTargetInRange && m_view == viewFlight);
            ReadTargetIcon(pdata->GetModel());
        }
        SetText(m_pstrTargetSignature, signature);
        SetIfChanged<bool>(m_pbHasTarget, bHasTarget);
    }
